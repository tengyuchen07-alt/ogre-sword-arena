#include "CharacterController.h"
namespace O = Ogre;
static const char *attacks[] = {"SliceVertical", "SliceHorizontal"};
// 根節點等比縮放 0.5，雙劍的局部座標由各自的握把骨骼帶動。
CharacterController::CharacterController(O::SceneManager *scene) {
  node = scene->getRootSceneNode()->createChildSceneNode();
  node->setScale(.5, .5, .5);
  body = scene->createEntity("Sinbad.mesh");
  node->attachObject(body);
  body->getSkeleton()->setBlendMode(O::ANIMBLEND_CUMULATIVE);
  for (int i = 0; i < 2; i++)
    tag[i] = body->attachObjectToBone(i ? "Handle.R" : "Handle.L", scene->createEntity("Sword.mesh"));
  body->getAnimationState("HandsClosed")->setEnabled(true);
}
// 角色只繞 Y 軸旋轉，正前方 f=(sin(yaw),0,cos(yaw))。
Blade CharacterController::pose(V root, double yaw, int attack, double time, bool moving) {
  node->setPosition(og(root));
  node->setOrientation(O::Quaternion(O::Radian(float(yaw)), O::Vector3::UNIT_Y));
  auto set = [&](O::AnimationState *&s, const char *name, bool loop) {
    if (s)
      s->setEnabled(false);
    s = body->getAnimationState(name);
    s->setEnabled(true);
    s->setLoop(loop);
    s->setTimePosition(float(time));
  };
  set(base, moving ? "RunBase" : "IdleBase", true);
  set(top, attack < 0 ? (moving ? "RunTop" : "IdleTop") : attacks[attack], attack < 0);
  // 每個 1/120 秒子步都更新骨架，避免讀到上一個渲染幀的劍刃位置。
  auto sk = body->getSkeleton();
  sk->setAnimationState(*body->getAllAnimationStates());
  sk->_updateTransforms();
  return sampleBlades(tag);
}
double CharacterController::length(int i) { return body->getAnimationState(attacks[i])->getLength(); }
