#include "CharacterController.h"
#include "CollisionDetection.h"
#include "ContactPath.h"
#include "FreeSlash.h"
#include "Swing.h"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <windows.h>
namespace O = Ogre;
int main(int argc, char **argv) try {
  //初始化ORGE引擎
  std::filesystem::current_path(std::filesystem::absolute(argv[0]).parent_path());
  O::Root engine("", "", "arena.log");
  engine.loadPlugin("RenderSystem_GL");
  engine.loadPlugin("Codec_STBI");
  engine.setRenderSystem(engine.getAvailableRenderers().front());
  engine.initialise(false);
  //建立遊戲視窗
  O::NameValuePairList opts;
  auto win = engine.createRenderWindow("Sword Arena", 1152, 720, false, &opts);
  //建立 3D 場景、角色、相機與光源
  auto &rg = O::ResourceGroupManager::getSingleton();
  rg.addResourceLocation(SDK "/Media/packs/Sinbad.zip", "Zip", "General");
  rg.initialiseAllResourceGroups();
  auto scene = engine.createSceneManager();
  CharacterController hero(scene);
  auto camera = scene->createCamera("View");
  auto eye = scene->getRootSceneNode()->createChildSceneNode();
  eye->attachObject(camera);
  eye->setFixedYawAxis(true);
  camera->setNearClipDistance(.1);
  camera->setAspectRatio(1.6);
  camera->setFOVy(O::Degree(46));
  win->addViewport(camera)->setBackgroundColour(O::ColourValue(.035, .065, .11));
  scene->setAmbientLight(O::ColourValue(.34, .37, .45));
  auto light = scene->createLight();
  light->setType(O::Light::LT_DIRECTIONAL);
  auto ln = scene->getRootSceneNode()->createChildSceneNode();
  ln->attachObject(light);
  ln->setDirection(-.6, -1, .45);
  auto mat = O::MaterialManager::getSingleton().create("Amber", "General");
  mat->setDiffuse(1, .49, .1, 1);
  mat->setAmbient(.8, .28, .06);
  mat->setSpecular(.7, .5, .25, 1);
  mat->setShininess(36);
  //建立 ManualObject
  auto manual = [&]() {
    auto m = scene->createManualObject();
    scene->getRootSceneNode()->attachObject(m);
    return m;
  };
  //建立地板
  auto floor = manual();
  auto line = O::MaterialManager::getSingleton().create("Grid", "General");
  line->setLightingEnabled(false);
  line->getTechnique(0)->getPass(0)->setVertexColourTracking(O::TVC_DIFFUSE);
  floor->begin("Grid", O::RenderOperation::OT_LINE_LIST);
  auto vertex = [&](double x, double z, bool gold = false) {
    floor->position(x, -3.75, z);
    if (gold)
      floor->colour(.9, .48, .15);
    else
      floor->colour(.105, .19, .27);
  };
  for (int i = -40; i <= 40; i++) {
    vertex(i, -40);
    vertex(i, 40);
    vertex(-40, i);
    vertex(40, i);
  }
  //讀取遊戲設定檔 arena.cfg
  double limit, recovery, cap, start[2], stop[2];
  int level;
  std::ifstream cfg("arena.cfg");
  if (!(cfg >> limit >> recovery >> level >> start[0] >> stop[0] >> start[1] >> stop[1] >> cap) ||
      !(cap > 0 && cap < 2) || level < 3 || level > 5 || limit < 3 || recovery <= 0)
    throw std::runtime_error("Invalid arena.cfg");
  //攻擊有效時段
  Windows windows{};
  for (int a = 0; a < 2; a++)
    windows[a].fill({start[a], stop[a]});
  // 第五、六列可選，分別覆寫垂直、水平攻擊的左右手時段。
  cfg >> std::ws;
  if (!cfg.eof())
    for (auto &pair : windows)
      for (auto &w : pair)
        if (!(cfg >> w.begin >> w.end))
          throw std::runtime_error("Incomplete sword windows");
  for (auto pair : windows)
    for (auto w : pair)
      if (!(w.begin >= 0 && w.begin <= w.end && w.end <= 1))
        throw std::runtime_error("Invalid sword window");
  //地上的橘線
  for (double r : {limit, 2., 2.08})
    for (int i = 0; i < 128; i++)
      for (int j : {i, i + 1})
        vertex(r * cos(j * O::Math::PI / 64), r * sin(j * O::Math::PI / 64), true);
  floor->end();
  //建立球體
  std::array<Mesh, 2> models{Mesh(level), Mesh(level)};
  for (auto &m : models) {
    m.recovery.duration = recovery;
    m.maxDepth = cap;
  }
  int mode = 1;
  bool paused = false, inspect = false;
  const char *names[] = {"0 Original Radial", "1 Improved Radial"};
  auto selectMode = [&](int i) {
    mode = i;
    models[i].dirty = true;
  };
  int hands = 3, view = 0;
  bool debug = false, keep = false;
  double az = 0, el = .08;
  auto wire = mat->clone("Wire");
  wire->getTechnique(0)->getPass(0)->setPolygonMode(O::PM_WIREFRAME);
  auto overlay = manual();
  overlay->setDynamic(true);
  // 輪替三份動態網格，降低 CPU 覆寫 GPU 尚在使用中資料的等待。
  std::array<O::ManualObject *, 3> buffers{manual(), manual(), manual()};
  for (auto obj : buffers) {
    obj->setDynamic(true);
    obj->setVisible(false);
  }
  int index = 0;
  auto ball = buffers[index];
  auto upload = [&]() {
    ball->setVisible(false);
    index = (index + 1) % buffers.size();
    ball = buffers[index];
    const bool init = ball->getNumSections() == 0;
    Mesh &mesh = models[mode];
    // 兩種模型同步更新接觸資料。模式 0 直接顯示；模式 1 平滑四輪並保留峰值。
    mesh.update(mode == 1 ? 4 : 0, mode == 1);
    if (init)
      ball->begin("Amber");
    else
      ball->beginUpdate(0);
    for (size_t i = 0; i < mesh.p.size(); i++) {
      ball->position(og(mesh.p[i]));
      ball->normal(og(mesh.n[i]));
      float q = float(clamp(mesh.surface[i] / cap, 0., 1.));
      ball->colour(.04f + .94f * q, .21f + .68f * (1 - std::abs(2 * q - 1)), .58f * (1 - q) + .09f);
    }
    for (auto [a, b, c] : mesh.f)
      ball->triangle(a, b, c);
    ball->end();
    ball->setMaterialName(0, view == 0 ? "Amber" : view == 1 ? "Wire" : "Grid");
    ball->setVisible(true);
    ball->setBoundingBox(O::AxisAlignedBox(-2, -2, -2, 2, 2, 2));
  };
  upload();
  HWND hwnd = nullptr;
  win->getCustomAttribute("WINDOW", &hwnd);
  bool replay = argc > 1 && std::string(argv[1]) == "replay";
  std::ifstream playback;
  std::ofstream record;
  if (replay) {
    playback.open("inputs.txt");
    if (!playback)
      throw std::runtime_error("No inputs.txt");
  } else {
    record.open("inputs.txt");
    record.precision(17);
  }
  V pos{0, 0, -limit};
  double yaw = 0, pitch = .29, t = 0;
  int count = 0, attack = -1;
  Paths runs{};
  Blade prev{};
  using Clock = std::chrono::steady_clock;
  auto last = Clock::now();
  double acc = 0, dt = 1. / 120;
  POINT mouse{};
  GetCursorPos(&mouse);
  bool held[256] = {};
  int request = -1;
  bool reset = false;
  bool freeMode = false;
  FreeSlash slash;
  auto sword = scene->getRootSceneNode()->createChildSceneNode();
  sword->attachObject(scene->createEntity("Sword.mesh"));
  sword->setScale(.5, .5, .5);
  auto orbit = [&]() {
    double theta = atan2(pos.x, pos.z) + az;
    eye->setPosition(og(V{sin(theta) * cos(el), sin(el), cos(theta) * cos(el)} * 5.55));
    eye->lookAt(O::Vector3::ZERO, O::Node::TS_WORLD);
  };
  while (!win->isClosed()) {
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
      if (msg.message == WM_QUIT)
        return 0;
      TranslateMessage(&msg);
      DispatchMessage(&msg);
    }
    if (win->isClosed() || !IsWindow(hwnd))
      break;
    auto down = [&](int key) {
      return GetForegroundWindow() == hwnd && (GetAsyncKeyState(key) & 0x8000) != 0;
    };
    auto pressed = [&](int key) {
      bool b = down(key), edge = b && !held[key];
      held[key] = b;
      return edge;
    };
    if (down(VK_ESCAPE))
      break;
    for (int i = 0; i < 2; i++)
      if (pressed('0' + i) || pressed(VK_NUMPAD0 + i))
        selectMode(i);
    if (pressed('V')) {
      view = (view + 1) % 3;
      ball->setMaterialName(0, view == 0 ? "Amber" : view == 1 ? "Wire" : "Grid");
    }
    if (pressed('B'))
      debug = !debug;
    if (pressed('H') && !freeMode && attack < 0 && !replay)
      hands = hands == 3 ? 1 : hands == 1 ? 2 : 3;
    if (pressed('P') && !replay)
      keep = !keep;
    if (pressed('L'))
      ln->yaw(O::Degree(45), O::Node::TS_WORLD);
    if (pressed('M') && !replay && attack < 0) {
      freeMode = !freeMode;
      inspect = freeMode;
      paused = false;
      request = -1;
      slash.step(models, {}, false, cap);
      for (auto &m : models)
        m.clearMarks();
    }
    if (pressed('C') && !freeMode)
      inspect = !inspect;
    if (pressed(VK_SPACE))
      paused = !paused;

    POINT cur;
    GetCursorPos(&cur);
    if (inspect && down(VK_RBUTTON)) {
      az -= (cur.x - mouse.x) * .007;
      el = clamp(el + (cur.y - mouse.y) * .007, -1.4, 1.4);
    } else if (!paused && down(VK_RBUTTON) && attack < 0) {
      yaw -= (cur.x - mouse.x) * .005;
      pitch = clamp(pitch + (cur.y - mouse.y) * .004, -.05, .85);
    }
    mouse = cur;
    if (pressed('R')) {
      reset = true;
      paused = false;
    }
    if (pressed('F') && !freeMode && attack < 0)
      request = 0;
    if (pressed('G') && !freeMode && attack < 0)
      request = 1;
    auto now = Clock::now();
    acc += std::min(.15, std::chrono::duration<double>(now - last).count());
    last = now;
    V forward{sin(yaw), 0, cos(yaw)}, right{-cos(yaw), 0, sin(yaw)};
    V hit{};
    bool cutting = false;
    if (freeMode && !replay) {
      orbit();
      POINT pt = cur;
      ScreenToClient(hwnd, &pt);
      RECT rect{};
      GetClientRect(hwnd, &rect);
      // 用視埠射線的第一個球面交點，只接受朝向鏡頭的表面。
      if (pt.x >= 0 && pt.y >= 0 && pt.x < rect.right && pt.y < rect.bottom) {
        auto ray = camera->getCameraToViewportRay(float(pt.x) / rect.right, float(pt.y) / rect.bottom);
        auto result = ray.intersects(O::Sphere(O::Vector3::ZERO, 2));
        if (result.first) {
          auto q = ray.getPoint(result.second);
          hit = V{q.x, q.y, q.z}.unit();
        }
      }
      cutting = down(VK_LBUTTON) && !down(VK_RBUTTON) && hit.len() > .5;
    }
    if (paused)
      acc = 0;
    // 固定 Δt=1/120 秒，單一渲染幀可包含多個模擬步。
    while (acc >= dt - 1e-10) {
      acc -= dt;

      double motionX, motionZ;
      if (replay) {
        std::string row;
        if (!std::getline(playback, row))
          return 0;
        std::istringstream in(row);
        if (!(in >> reset >> yaw >> pitch >> request >> motionX >> motionZ))
          throw std::runtime_error("Invalid replay");
        if (!(in >> hands >> keep)) {
          hands = 3;
          keep = false;
        }
        bool wasFree = freeMode;
        if (!(in >> freeMode >> cutting >> hit.x >> hit.y >> hit.z)) {
          freeMode = false;
          cutting = false;
          hit = {};
        }
        if (wasFree != freeMode) {
          inspect = freeMode;
          slash.step(models, {}, false, cap);
          for (auto &m : models)
            m.clearMarks();
        }
        if (request < -1 || request > 1 || hands < 1 || hands > 3)
          throw std::runtime_error("Invalid action");
      }
      for (auto &model : models) {
        model.recovery.persistent = keep;
        model.advance(dt);
      }
      if (reset) {
        pos = {0, 0, -limit};
        yaw = t = 0;
        pitch = .29;
        az = 0;
        el = .08;
        attack = request = -1;
        runs = {};
        slash = {};
        cutting = false;
        hit = {};
        for (auto &model : models)
          model.reset();
        count = 0;
      }
      forward = {sin(yaw), 0, cos(yaw)};
      right = {-cos(yaw), 0, sin(yaw)};
      V motion = (forward * (down('W') - down('S')) + right * (down('D') - down('A'))).unit();
      if (replay)
        motion = {motionX, 0, motionZ};
      if (record.is_open())
        record << reset << " " << yaw << " " << pitch << " " << request << " " << motion.x << " "
               << motion.z << " " << hands << " " << keep << " " << freeMode << " " << cutting << " "
               << hit.x << " " << hit.y << " " << hit.z << "\n";
      reset = false;
      if (freeMode) {
        slash.step(models, hit, cutting, cap);
        continue;
      }
      if (request >= 0) {
        attack = request;
        request = -1;
        t = 0;
        count = 0;
        runs = {};
        for (auto &model : models)
          model.clearMarks();
        prev = hero.pose(pos + V{0, -1.25, 0}, yaw, attack, 0);
      }
      if (attack < 0)
        pos = moveRoot(pos, motion * (dt * 4), limit);
      double len = attack < 0 ? 1 : hero.length(attack), old = t;
      t += dt;
      if (attack >= 0)
        t = std::min(len, t);
      Blade b = hero.pose(pos + V{0, -1.25, 0}, yaw, attack, t, attack < 0 && motion.len() > 0);
      if (attack >= 0) {
        count += traceSwing(hero, pos + V{0, -1.25, 0}, yaw, attack, old, t, windows, hands, runs,
                            models, prev, b);
      }
      prev = b;
      if (attack >= 0 && t >= len - 1e-8) {
        for (auto &model : models)
          model.finish();
        attack = -1;
        t = 0;
      }
    }
    {
      char title[300];
      auto &selected = models[mode];
      snprintf(title, sizeof title,
               "%s %s | %s | H:%s P:%s | %s %.2fs  range %.2f  depth %.3f  L%zu R%zu | B paths  V view  "
               "C orbit",
               names[mode], paused ? "PAUSED" : "",
               view == 0   ? "Lit"
               : view == 1 ? "Wire"
                           : "Depth",
               hands == 3   ? "Both"
               : hands == 1 ? "Left"
                            : "Right",
               keep ? "Hold" : "Recover", hero.animation(), t, pos.len(), selected.peak(),
               selected.marks[0].size(), selected.marks[1].size());
      if (freeMode)
        snprintf(title, sizeof title,
                 "FREE %s %s | Drag LMB: slash   RMB: orbit   P: %s   R: reset   B: path   V: view   M: "
                 "exit | depth %.3f",
                 names[mode], paused ? "PAUSED" : "", keep ? "Hold" : "Recover", selected.peak());
      else
        strcat_s(title, "  M free slash");
      SetWindowTextA(hwnd, title);
    }
    if (models[mode].dirty)
      upload();
    V focus = pos + forward * 3 + V{0, -.85, 0} + right * 1.35;
    eye->setPosition(og(focus + right * 2.8 - forward * (12 * cos(pitch)) + V{0, 12 * sin(pitch), 0}));
    eye->lookAt(og(focus), O::Node::TS_WORLD);
    hero.show(!inspect);
    floor->setVisible(!(inspect));
    if (inspect)
      orbit();
    sword->setVisible(freeMode && slash.active);
    if (freeMode && slash.active) {
      // 將模型護手與劍尖對準用於碰撞的實際劍段。
      O::Vector3 tip(0, .684635f, 5.51631f), base(0, 0, .86f);
      auto rot = (tip - base).getRotationTo(og(slash.blade[16] - slash.blade[0]));
      sword->setOrientation(rot);
      sword->setPosition(og(slash.blade[16]) - rot * (tip * .5f));
    }
    overlay->setVisible(debug);
    if (debug) {
      overlay->clear();
      overlay->begin("Grid", O::RenderOperation::OT_LINE_LIST);
      if (freeMode && !slash.active && models[mode].marks[0].empty()) {
        for (int i = 0; i < 2; i++) {
          overlay->position(0, 0, 0);
          overlay->colour(0.f, 0.f, 0.f);
        }
      }
      for (int j = 0; j < 2; j++) {
        auto vertex = [&](V x) {
          overlay->position(og(x));
          overlay->colour(j ? 1.f : .05f, j ? .17f : 1.f, j ? .65f : 1.f);
        };
        auto cross = [&](V x, double r) {
          for (V e : {V{r, 0, 0}, V{0, r, 0}, V{0, 0, r}}) {
            vertex(x - e);
            vertex(x + e);
          }
        };
        if (freeMode && j == 1)
          continue;
        const Blade &shown = freeMode ? slash.blade : prev;
        if (!freeMode || slash.active) {
          vertex(shown[j * 17]);
          vertex(shown[j * 17 + 16]);
          for (int k = 0; k < 17; k++)
            cross(shown[j * 17 + k], .034);
        }
        for (V x : models[mode].marks[j])
          cross(x * 1.003, .014);
      }
      overlay->end();
    }
    if (!engine.renderOneFrame())
      break;
    Sleep(1);
  }

  return 0;
} catch (std::exception &e) {
  std::ofstream("failure.txt") << e.what();
  return 1;
}
