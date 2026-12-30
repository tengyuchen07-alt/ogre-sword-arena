#include "CharacterController.h"
#include "CollisionDetection.h"
#include "ContactPath.h"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <windows.h>
namespace O = Ogre;
int main(int argc, char **argv) try {
  std::filesystem::current_path(std::filesystem::absolute(argv[0]).parent_path());
  O::Root engine("", "", "arena.log");
  engine.loadPlugin("RenderSystem_GL");
  engine.loadPlugin("Codec_STBI");
  engine.setRenderSystem(engine.getAvailableRenderers().front());
  engine.initialise(false);
  O::NameValuePairList opts;
  auto win = engine.createRenderWindow("Sword Arena", 1152, 720, false, &opts);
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
  auto manual = [&]() {
    auto m = scene->createManualObject();
    scene->getRootSceneNode()->attachObject(m);
    return m;
  };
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
  double limit, recovery, cap, start[2], stop[2];
  int level;
  std::ifstream cfg("arena.cfg");
  if (!(cfg >> limit >> recovery >> level >> start[0] >> stop[0] >> start[1] >> stop[1] >> cap) ||
      !(cap > 0 && cap < 2) || level < 3 || level > 5 || limit < 3 || recovery <= 0)
    throw std::runtime_error("Invalid arena.cfg");
  for (double r : {limit, 2., 2.08})
    for (int i = 0; i < 128; i++)
      for (int j : {i, i + 1})
        vertex(r * cos(j * O::Math::PI / 64), r * sin(j * O::Math::PI / 64), true);
  floor->end();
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
  auto ball = manual();
  ball->setDynamic(true);
  auto upload = [&](bool init) {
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
    }
    for (auto [a, b, c] : mesh.f)
      ball->triangle(a, b, c);
    ball->end();
    ball->setBoundingBox(O::AxisAlignedBox(-2, -2, -2, 2, 2, 2));
  };
  upload(true);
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
    if (pressed('C'))
      inspect = !inspect;
    if (pressed(VK_SPACE))
      paused = !paused;

    POINT cur;
    GetCursorPos(&cur);
    if (!paused && down(VK_RBUTTON) && attack < 0) {
      yaw -= (cur.x - mouse.x) * .005;
      pitch = clamp(pitch + (cur.y - mouse.y) * .004, -.05, .85);
    }
    mouse = cur;
    if (pressed('R')) {
      reset = true;
      paused = false;
    }
    if (pressed('F') && attack < 0)
      request = 0;
    if (pressed('G') && attack < 0)
      request = 1;
    auto now = Clock::now();
    acc += std::min(.15, std::chrono::duration<double>(now - last).count());
    last = now;
    V forward{sin(yaw), 0, cos(yaw)}, right{-cos(yaw), 0, sin(yaw)};
    if (paused)
      acc = 0;
    // 固定 Δt=1/120 秒，單一渲染幀可包含多個模擬步。
    while (acc >= dt - 1e-10) {
      acc -= dt;
      for (auto &model : models)
        model.advance(dt);
      double motionX, motionZ;
      if (replay && !(playback >> reset >> yaw >> pitch >> request >> motionX >> motionZ))
        return 0;
      if (reset) {
        pos = {0, 0, -limit};
        yaw = t = 0;
        pitch = .29;
        attack = request = -1;
        runs = {};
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
               << motion.z << "\n";
      reset = false;
      if (request >= 0) {
        attack = request;
        request = -1;
        t = 0;
        count = 0;
        runs = {};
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
        // 將動畫比例乘以片長，再轉成這一步內的時間參數，裁掉無效時段。
        double l = std::max(0., (start[attack] * len - old) / dt),
               h = std::min(1., (stop[attack] * len - old) / dt);
        if (l < h)
          count += processContacts(runs, models, prev, b, l, h);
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
      snprintf(title, sizeof title,
               "%s  |  %s  %s %.2f s   range %.2f  depth %.3f   contacts %d   "
               "|   0/1   C close-up   Space pause   F/G   R",
               names[mode], paused ? "PAUSED" : "", hero.animation(), t, pos.len(), models[mode].peak(),
               count);
      SetWindowTextA(hwnd, title);
    }
    if (models[mode].dirty)
      upload(false);
    V focus = pos + forward * 3 + V{0, -.85, 0} + right * 1.35;
    eye->setPosition(og(focus + right * 2.8 - forward * (12 * cos(pitch)) + V{0, 12 * sin(pitch), 0}));
    eye->lookAt(og(focus), O::Node::TS_WORLD);
    hero.show(!inspect);
    floor->setVisible(!(inspect));
    if (inspect) {
      eye->setPosition(og(pos.unit() * 5.55 + V{0, .45, 0}));
      eye->lookAt(O::Vector3::ZERO, O::Node::TS_WORLD);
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
