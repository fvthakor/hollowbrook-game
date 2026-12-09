#pragma once

namespace pf {

struct InputState {
  float moveX = 0.0f;          // -1 left .. +1 right
  float moveY = 0.0f;          // -1 back/brake .. +1 forward/throttle
  float lookDeltaX = 0.0f;
  float lookDeltaY = 0.0f;
  bool sprint = false;
  bool jumpPressed = false;
  bool handbrake = false;
  bool interactPressed = false;
  bool firePressed = false;
  bool fireDown = false;
  bool cameraTogglePressed = false;
  bool hornPressed = false;
  bool repaintPressed = false;  // R: repaint the car at the workshop
  bool lookBack = false;  // hold: camera swings behind the car (C)
};

}  // namespace pf
