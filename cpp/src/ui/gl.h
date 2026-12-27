// Minimal OpenGL 3.3-laster for plottet (uten systemets GL-hoder)
#pragma once
#include <cstddef>
#include <cstdint>

#if defined(_WIN32)
#define NCGL_API __stdcall
#else
#define NCGL_API
#endif

typedef unsigned int GLenum; typedef unsigned char GLboolean; typedef unsigned int GLbitfield; typedef int GLint; typedef int GLsizei;
typedef unsigned int GLuint; typedef float GLfloat; typedef char GLchar; typedef std::ptrdiff_t GLsizeiptr; typedef std::ptrdiff_t GLintptr; typedef void GLvoid; typedef unsigned char GLubyte;

#define GL_FALSE 0
#define GL_TRUE 1
#define GL_FLOAT 0x1406
#define GL_UNSIGNED_BYTE 0x1401
#define GL_TRIANGLES 0x0004
#define GL_TRIANGLE_STRIP 0x0005
#define GL_LINES 0x0001
#define GL_ARRAY_BUFFER 0x8892
#define GL_STATIC_DRAW 0x88E4
#define GL_DYNAMIC_DRAW 0x88E8
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_INFO_LOG_LENGTH 0x8B84
#define GL_TEXTURE_2D 0x0DE1
#define GL_RGBA 0x1908
#define GL_RGBA8 0x8058
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_LINEAR 0x2601
#define GL_NEAREST 0x2600
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_FRAMEBUFFER 0x8D40
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_RENDERBUFFER 0x8D41
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_BLEND 0x0BE2
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_ONE 1
#define GL_SCISSOR_TEST 0x0C11
#define GL_DEPTH_TEST 0x0B71
#define GL_MULTISAMPLE 0x809D
#define GL_MAX_SAMPLES 0x8D57
#define GL_FRAMEBUFFER_BINDING 0x8CA6
#define GL_VIEWPORT 0x0BA2
#define GL_PACK_ALIGNMENT 0x0D05
#define GL_VERSION 0x1F02
#define GL_RENDERER 0x1F01
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_UNSIGNED_INT 0x1405
#define GL_BYTE 0x1400
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_DEPTH_COMPONENT24 0x81A6
#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_LESS 0x0201
#define GL_LEQUAL 0x0203
#define GL_POLYGON_OFFSET_FILL 0x8037

#define NCGL_FUNCS(X)                                                                                                  \
  X(void, GenBuffers, (GLsizei n, GLuint* b))                                                                          \
  X(void, BindBuffer, (GLenum t, GLuint b))                                                                            \
  X(void, BufferData, (GLenum t, GLsizeiptr s, const void* d, GLenum u))                                               \
  X(void, DeleteBuffers, (GLsizei n, const GLuint* b))                                                                 \
  X(void, GenVertexArrays, (GLsizei n, GLuint* a))                                                                     \
  X(void, BindVertexArray, (GLuint a))                                                                                 \
  X(void, DeleteVertexArrays, (GLsizei n, const GLuint* a))                                                            \
  X(void, EnableVertexAttribArray, (GLuint i))                                                                         \
  X(void, VertexAttribPointer, (GLuint i, GLint s, GLenum t, GLboolean n, GLsizei st, const void* p))                  \
  X(void, VertexAttribDivisor, (GLuint i, GLuint d))                                                                   \
  X(void, DrawArraysInstanced, (GLenum m, GLint f, GLsizei c, GLsizei n))                                              \
  X(void, DrawArrays, (GLenum m, GLint f, GLsizei c))                                                                  \
  X(GLuint, CreateShader, (GLenum t))                                                                                  \
  X(void, ShaderSource, (GLuint s, GLsizei c, const GLchar* const* str, const GLint* l))                               \
  X(void, CompileShader, (GLuint s))                                                                                   \
  X(void, GetShaderiv, (GLuint s, GLenum p, GLint* v))                                                                 \
  X(void, GetShaderInfoLog, (GLuint s, GLsizei m, GLsizei* l, GLchar* i))                                              \
  X(GLuint, CreateProgram, ())                                                                                         \
  X(void, AttachShader, (GLuint p, GLuint s))                                                                          \
  X(void, LinkProgram, (GLuint p))                                                                                     \
  X(void, GetProgramiv, (GLuint p, GLenum n, GLint* v))                                                                \
  X(void, GetProgramInfoLog, (GLuint p, GLsizei m, GLsizei* l, GLchar* i))                                             \
  X(void, UseProgram, (GLuint p))                                                                                      \
  X(GLint, GetUniformLocation, (GLuint p, const GLchar* n))                                                            \
  X(void, Uniform1f, (GLint l, GLfloat v))                                                                             \
  X(void, Uniform1i, (GLint l, GLint v))                                                                               \
  X(void, Uniform2f, (GLint l, GLfloat a, GLfloat b))                                                                  \
  X(void, Uniform3fv, (GLint l, GLsizei c, const GLfloat* v))                                                          \
  X(void, Uniform4f, (GLint l, GLfloat a, GLfloat b, GLfloat c, GLfloat d))                                            \
  X(void, DeleteShader, (GLuint s))                                                                                    \
  X(void, DeleteProgram, (GLuint p))                                                                                   \
  X(void, GenFramebuffers, (GLsizei n, GLuint* f))                                                                     \
  X(void, BindFramebuffer, (GLenum t, GLuint f))                                                                       \
  X(void, FramebufferTexture2D, (GLenum t, GLenum a, GLenum tt, GLuint tex, GLint l))                                  \
  X(GLenum, CheckFramebufferStatus, (GLenum t))                                                                        \
  X(void, DeleteFramebuffers, (GLsizei n, const GLuint* f))                                                            \
  X(void, GenRenderbuffers, (GLsizei n, GLuint* r))                                                                    \
  X(void, BindRenderbuffer, (GLenum t, GLuint r))                                                                      \
  X(void, RenderbufferStorageMultisample, (GLenum t, GLsizei s, GLenum f, GLsizei w, GLsizei h))                       \
  X(void, FramebufferRenderbuffer, (GLenum t, GLenum a, GLenum rt, GLuint r))                                          \
  X(void, DeleteRenderbuffers, (GLsizei n, const GLuint* r))                                                           \
  X(void, BlitFramebuffer, (GLint a, GLint b, GLint c, GLint d, GLint e, GLint f, GLint g, GLint h, GLbitfield m, GLenum fl)) \
  X(void, GenTextures, (GLsizei n, GLuint* t))                                                                         \
  X(void, BindTexture, (GLenum t, GLuint x))                                                                           \
  X(void, TexImage2D, (GLenum t, GLint l, GLint i, GLsizei w, GLsizei h, GLint b, GLenum f, GLenum ty, const void* d)) \
  X(void, TexParameteri, (GLenum t, GLenum p, GLint v))                                                                \
  X(void, DeleteTextures, (GLsizei n, const GLuint* t))                                                                \
  X(void, Viewport, (GLint x, GLint y, GLsizei w, GLsizei h))                                                          \
  X(void, ClearColor, (GLfloat r, GLfloat g, GLfloat b, GLfloat a))                                                    \
  X(void, Clear, (GLbitfield m))                                                                                       \
  X(void, Enable, (GLenum c))                                                                                          \
  X(void, Disable, (GLenum c))                                                                                         \
  X(void, BlendFunc, (GLenum s, GLenum d))                                                                             \
  X(void, BlendFuncSeparate, (GLenum a, GLenum b, GLenum c, GLenum d))                                                 \
  X(void, ReadPixels, (GLint x, GLint y, GLsizei w, GLsizei h, GLenum f, GLenum t, void* p))                           \
  X(void, GetIntegerv, (GLenum p, GLint* v))                                                                           \
  X(void, PixelStorei, (GLenum p, GLint v))                                                                            \
  X(const GLubyte*, GetString, (GLenum n))                                                                              \
  X(void, DrawElements, (GLenum m, GLsizei c, GLenum t, const void* i))                                                \
  X(void, ColorMask, (GLboolean r, GLboolean g, GLboolean b, GLboolean a))                                                                 \
  X(void, DepthFunc, (GLenum f))                                                                                       \
  X(void, DepthMask, (GLboolean f))                                                                                    \
  X(void, ClearDepth, (double d))                                                                                      \
  X(void, PolygonOffset, (GLfloat f, GLfloat u))                                                                       \
  X(void, Uniform3f, (GLint l, GLfloat a, GLfloat b, GLfloat c))

#define NCGL_DECL(R, N, A) typedef R(NCGL_API* PFN_ncgl##N) A; extern PFN_ncgl##N ncgl##N;
NCGL_FUNCS(NCGL_DECL)
#undef NCGL_DECL

bool ncglLoad();  // etter at GL-konteksten er laget

#define glGenBuffers ncglGenBuffers
#define glBindBuffer ncglBindBuffer
#define glBufferData ncglBufferData
#define glDeleteBuffers ncglDeleteBuffers
#define glGenVertexArrays ncglGenVertexArrays
#define glBindVertexArray ncglBindVertexArray
#define glDeleteVertexArrays ncglDeleteVertexArrays
#define glEnableVertexAttribArray ncglEnableVertexAttribArray
#define glVertexAttribPointer ncglVertexAttribPointer
#define glVertexAttribDivisor ncglVertexAttribDivisor
#define glDrawArraysInstanced ncglDrawArraysInstanced
#define glDrawArrays ncglDrawArrays
#define glCreateShader ncglCreateShader
#define glShaderSource ncglShaderSource
#define glCompileShader ncglCompileShader
#define glGetShaderiv ncglGetShaderiv
#define glGetShaderInfoLog ncglGetShaderInfoLog
#define glCreateProgram ncglCreateProgram
#define glAttachShader ncglAttachShader
#define glLinkProgram ncglLinkProgram
#define glGetProgramiv ncglGetProgramiv
#define glGetProgramInfoLog ncglGetProgramInfoLog
#define glUseProgram ncglUseProgram
#define glGetUniformLocation ncglGetUniformLocation
#define glUniform1f ncglUniform1f
#define glUniform1i ncglUniform1i
#define glUniform2f ncglUniform2f
#define glUniform3fv ncglUniform3fv
#define glUniform4f ncglUniform4f
#define glDeleteShader ncglDeleteShader
#define glDeleteProgram ncglDeleteProgram
#define glGenFramebuffers ncglGenFramebuffers
#define glBindFramebuffer ncglBindFramebuffer
#define glFramebufferTexture2D ncglFramebufferTexture2D
#define glCheckFramebufferStatus ncglCheckFramebufferStatus
#define glDeleteFramebuffers ncglDeleteFramebuffers
#define glGenRenderbuffers ncglGenRenderbuffers
#define glBindRenderbuffer ncglBindRenderbuffer
#define glRenderbufferStorageMultisample ncglRenderbufferStorageMultisample
#define glFramebufferRenderbuffer ncglFramebufferRenderbuffer
#define glDeleteRenderbuffers ncglDeleteRenderbuffers
#define glBlitFramebuffer ncglBlitFramebuffer
#define glGenTextures ncglGenTextures
#define glBindTexture ncglBindTexture
#define glTexImage2D ncglTexImage2D
#define glTexParameteri ncglTexParameteri
#define glDeleteTextures ncglDeleteTextures
#define glViewport ncglViewport
#define glClearColor ncglClearColor
#define glClear ncglClear
#define glEnable ncglEnable
#define glDisable ncglDisable
#define glBlendFunc ncglBlendFunc
#define glBlendFuncSeparate ncglBlendFuncSeparate
#define glReadPixels ncglReadPixels
#define glGetIntegerv ncglGetIntegerv
#define glPixelStorei ncglPixelStorei
#define glGetString ncglGetString
#define glDrawElements ncglDrawElements
#define glColorMask ncglColorMask
#define glDepthFunc ncglDepthFunc
#define glDepthMask ncglDepthMask
#define glClearDepth ncglClearDepth
#define glPolygonOffset ncglPolygonOffset
#define glUniform3f ncglUniform3f
