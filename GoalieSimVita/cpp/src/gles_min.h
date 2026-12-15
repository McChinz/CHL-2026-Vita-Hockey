// The few OpenGL ES 3 declarations the renderer uses, written out for the PC check build (gles_check.cpp renders
// through Mesa, which ships the library but not always the headers). Android builds use <GLES3/gl3.h>.
#pragma once
#include <cstdint>
#include <cstddef>
typedef unsigned int GLenum, GLuint, GLbitfield; typedef int GLint, GLsizei; typedef unsigned char GLboolean; typedef float GLfloat;
typedef char GLchar; typedef ptrdiff_t GLintptr, GLsizeiptr; typedef void GLvoid;
#define GL_FALSE 0
#define GL_TRUE 1
#define GL_TRIANGLES 0x0004
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_ONE 1
#define GL_FUNC_ADD 0x8006
#define GL_MIN 0x8007
#define GL_DEPTH_TEST 0x0B71
#define GL_BLEND 0x0BE2
#define GL_CULL_FACE 0x0B44
#define GL_SCISSOR_TEST 0x0C11
#define GL_LEQUAL 0x0203
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_LINEAR 0x2601
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
#define GL_REPEAT 0x2901
#define GL_RGBA 0x1908
#define GL_RGBA8 0x8058
#define GL_UNSIGNED_BYTE 0x1401
#define GL_FLOAT 0x1406
#define GL_ARRAY_BUFFER 0x8892
#define GL_STREAM_DRAW 0x88E0
#define GL_STATIC_DRAW 0x88E4
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_FRAMEBUFFER 0x8D40
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_RENDERBUFFER 0x8D41
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_DEPTH_COMPONENT24 0x81A6
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_NEAREST 0x2600
#define GL_PACK_ALIGNMENT 0x0D05
extern "C" {
GLuint glCreateShader(GLenum); void glShaderSource(GLuint, GLsizei, const GLchar *const *, const GLint *); void glCompileShader(GLuint);
void glGetShaderiv(GLuint, GLenum, GLint *); void glGetShaderInfoLog(GLuint, GLsizei, GLsizei *, GLchar *);
GLuint glCreateProgram(); void glAttachShader(GLuint, GLuint); void glBindAttribLocation(GLuint, GLuint, const GLchar *); void glLinkProgram(GLuint);
void glGetProgramiv(GLuint, GLenum, GLint *); void glGetProgramInfoLog(GLuint, GLsizei, GLsizei *, GLchar *); void glUseProgram(GLuint);
GLint glGetUniformLocation(GLuint, const GLchar *); void glUniformMatrix4fv(GLint, GLsizei, GLboolean, const GLfloat *); void glUniform1i(GLint, GLint); void glUniform1f(GLint, GLfloat);
void glGenBuffers(GLsizei, GLuint *); void glDeleteBuffers(GLsizei, const GLuint *); void glBindBuffer(GLenum, GLuint);
void glBufferData(GLenum, GLsizeiptr, const void *, GLenum); void glBufferSubData(GLenum, GLintptr, GLsizeiptr, const void *);
void glEnableVertexAttribArray(GLuint); void glDisableVertexAttribArray(GLuint); void glVertexAttribPointer(GLuint, GLint, GLenum, GLboolean, GLsizei, const void *); void glVertexAttrib2f(GLuint, GLfloat, GLfloat);
void glDrawArrays(GLenum, GLint, GLsizei); void glEnable(GLenum); void glDisable(GLenum); void glBlendFunc(GLenum, GLenum); void glBlendEquation(GLenum);
void glDepthMask(GLboolean); void glDepthFunc(GLenum); void glClearColor(GLfloat, GLfloat, GLfloat, GLfloat); void glClear(GLbitfield); void glViewport(GLint, GLint, GLsizei, GLsizei); void glScissor(GLint, GLint, GLsizei, GLsizei);
void glGenTextures(GLsizei, GLuint *); void glDeleteTextures(GLsizei, const GLuint *); void glBindTexture(GLenum, GLuint); void glTexParameteri(GLenum, GLenum, GLint);
void glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *); void glActiveTexture(GLenum);
void glGenerateMipmap(GLenum);
void glReadPixels(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *); void glPixelStorei(GLenum, GLint); GLenum glGetError();
void glGenFramebuffers(GLsizei, GLuint *); void glBindFramebuffer(GLenum, GLuint); void glGenRenderbuffers(GLsizei, GLuint *); void glBindRenderbuffer(GLenum, GLuint);
void glRenderbufferStorageMultisample(GLenum, GLsizei, GLenum, GLsizei, GLsizei); void glFramebufferRenderbuffer(GLenum, GLenum, GLenum, GLuint);
GLenum glCheckFramebufferStatus(GLenum); void glBlitFramebuffer(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum); void glFinish();
}
