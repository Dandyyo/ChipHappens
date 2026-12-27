#include "gl.h"

#include <GLFW/glfw3.h>

#define NCGL_DEF(R, N, A) PFN_ncgl##N ncgl##N = nullptr;
NCGL_FUNCS(NCGL_DEF)
#undef NCGL_DEF

bool ncglLoad() {
  bool ok = true;
#define NCGL_LOAD(R, N, A) ncgl##N = (PFN_ncgl##N)glfwGetProcAddress("gl" #N); if (!ncgl##N) ok = false;
  NCGL_FUNCS(NCGL_LOAD)
#undef NCGL_LOAD
  return ok;
}
