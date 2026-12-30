#pragma once
#include "BladeTracker.h"
#include <Ogre.h>
inline Ogre::Vector3 og(V a) { return {float(a.x), float(a.y), float(a.z)}; }
class CharacterController {
  Ogre::SceneNode *node;
  Ogre::Entity *body;
  Ogre::TagPoint *tag[2];
  Ogre::AnimationState *top = nullptr, *base = nullptr;

public:
  explicit CharacterController(Ogre::SceneManager *scene);
  Blade pose(V root, double yaw, int attack, double time, bool moving = false);
  double length(int i);
  void show(bool visible) { node->setVisible(visible); }
  const char *animation() const { return top ? top->getAnimationName().c_str() : "Idle"; }
};
