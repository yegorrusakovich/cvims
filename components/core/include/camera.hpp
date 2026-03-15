#ifndef CVIMS_CAMERA_CAMERA_H_
#define CVIMS_CAMERA_CAMERA_H_

#include <esp_camera.h>

#include "frame.hpp"

class Camera {
 public:
  bool Init();
  ~Camera();

  void RetriveFrame();
  void FreeFrame();

  bool HaveFrame() const;
  Frame GetFrame() const;

 private:
  camera_config_t config_ = {};
  camera_fb_t const * curr_frame_ = nullptr;
};

struct FrameGuard {
  FrameGuard(Camera & cam) : cam_{cam} { cam_.RetriveFrame(); }
  bool Have() const { return cam_.HaveFrame(); }
  Frame Get() const { return cam_.GetFrame(); }
  ~FrameGuard() { cam_.FreeFrame(); }

 private:
  Camera& cam_;
};

#endif
