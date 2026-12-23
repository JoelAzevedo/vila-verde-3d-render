// OpenGL entry points: glad on desktop, the system headers when compiled for the browser.
#pragma once
#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#else
#include "glad/gl.h"
#endif
