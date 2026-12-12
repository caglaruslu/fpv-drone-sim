// gl_load.h - part of main.c: the OpenGL ES 3 functions the game uses, fetched at run time through SDL.
// Not linked against libGLESv2: every firmware ships its own GPU driver, under its own library name
// (libGLESv2.so, libGLESv2.so.2, libmali.so, ...); SDL loads whichever the system uses.
#include <GLES3/gl3.h>
#define GL_FUNCS(X) \
    X(glAttachShader) \
    X(glBindAttribLocation) \
    X(glBindBuffer) \
    X(glBindFramebuffer) \
    X(glBindRenderbuffer) \
    X(glBindTexture) \
    X(glBindVertexArray) \
    X(glBlendFunc) \
    X(glBlitFramebuffer) \
    X(glBufferData) \
    X(glCheckFramebufferStatus) \
    X(glClear) \
    X(glClearColor) \
    X(glCompileShader) \
    X(glCreateProgram) \
    X(glCreateShader) \
    X(glDeleteFramebuffers) \
    X(glDeleteRenderbuffers) \
    X(glDepthFunc) \
    X(glDepthMask) \
    X(glDepthRangef) \
    X(glDisable) \
    X(glDrawArrays) \
    X(glDrawElements) \
    X(glEnable) \
    X(glEnableVertexAttribArray) \
    X(glFinish) \
    X(glFramebufferRenderbuffer) \
    X(glGenBuffers) \
    X(glGenFramebuffers) \
    X(glGenRenderbuffers) \
    X(glGenTextures) \
    X(glGenVertexArrays) \
    X(glGenerateMipmap) \
    X(glGetIntegerv) \
    X(glGetProgramInfoLog) \
    X(glGetProgramiv) \
    X(glGetShaderInfoLog) \
    X(glGetShaderiv) \
    X(glGetString) \
    X(glGetUniformLocation) \
    X(glInvalidateFramebuffer) \
    X(glLinkProgram) \
    X(glPixelStorei) \
    X(glPolygonOffset) \
    X(glReadPixels) \
    X(glRenderbufferStorage) \
    X(glShaderSource) \
    X(glStencilFunc) \
    X(glStencilOp) \
    X(glTexImage2D) \
    X(glTexImage3D) \
    X(glTexParameterf) \
    X(glTexParameteri) \
    X(glTexSubImage3D) \
    X(glUniform1i) \
    X(glUniform2f) \
    X(glUniform4f) \
    X(glUniformMatrix4fv) \
    X(glUseProgram) \
    X(glVertexAttribPointer) \
    X(glViewport)
#define GL_PTR(f) static __typeof__(f) *p_##f;
GL_FUNCS(GL_PTR)
static int gl_load(void) {
    int ok = 1;
#define GL_GET(f) if (!(p_##f = (__typeof__(f) *)SDL_GL_GetProcAddress(#f))) { fprintf(stderr, "GL: no %s\n", #f); ok = 0; }
    GL_FUNCS(GL_GET)
    return ok;
}
#define glAttachShader p_glAttachShader
#define glBindAttribLocation p_glBindAttribLocation
#define glBindBuffer p_glBindBuffer
#define glBindFramebuffer p_glBindFramebuffer
#define glBindRenderbuffer p_glBindRenderbuffer
#define glBindTexture p_glBindTexture
#define glBindVertexArray p_glBindVertexArray
#define glBlendFunc p_glBlendFunc
#define glBlitFramebuffer p_glBlitFramebuffer
#define glBufferData p_glBufferData
#define glCheckFramebufferStatus p_glCheckFramebufferStatus
#define glClear p_glClear
#define glClearColor p_glClearColor
#define glCompileShader p_glCompileShader
#define glCreateProgram p_glCreateProgram
#define glCreateShader p_glCreateShader
#define glDeleteFramebuffers p_glDeleteFramebuffers
#define glDeleteRenderbuffers p_glDeleteRenderbuffers
#define glDepthFunc p_glDepthFunc
#define glDepthMask p_glDepthMask
#define glDepthRangef p_glDepthRangef
#define glDisable p_glDisable
#define glDrawArrays p_glDrawArrays
#define glDrawElements p_glDrawElements
#define glEnable p_glEnable
#define glEnableVertexAttribArray p_glEnableVertexAttribArray
#define glFinish p_glFinish
#define glFramebufferRenderbuffer p_glFramebufferRenderbuffer
#define glGenBuffers p_glGenBuffers
#define glGenFramebuffers p_glGenFramebuffers
#define glGenRenderbuffers p_glGenRenderbuffers
#define glGenTextures p_glGenTextures
#define glGenVertexArrays p_glGenVertexArrays
#define glGenerateMipmap p_glGenerateMipmap
#define glGetIntegerv p_glGetIntegerv
#define glGetProgramInfoLog p_glGetProgramInfoLog
#define glGetProgramiv p_glGetProgramiv
#define glGetShaderInfoLog p_glGetShaderInfoLog
#define glGetShaderiv p_glGetShaderiv
#define glGetString p_glGetString
#define glGetUniformLocation p_glGetUniformLocation
#define glInvalidateFramebuffer p_glInvalidateFramebuffer
#define glLinkProgram p_glLinkProgram
#define glPixelStorei p_glPixelStorei
#define glPolygonOffset p_glPolygonOffset
#define glReadPixels p_glReadPixels
#define glRenderbufferStorage p_glRenderbufferStorage
#define glShaderSource p_glShaderSource
#define glStencilFunc p_glStencilFunc
#define glStencilOp p_glStencilOp
#define glTexImage2D p_glTexImage2D
#define glTexImage3D p_glTexImage3D
#define glTexParameterf p_glTexParameterf
#define glTexParameteri p_glTexParameteri
#define glTexSubImage3D p_glTexSubImage3D
#define glUniform1i p_glUniform1i
#define glUniform2f p_glUniform2f
#define glUniform4f p_glUniform4f
#define glUniformMatrix4fv p_glUniformMatrix4fv
#define glUseProgram p_glUseProgram
#define glVertexAttribPointer p_glVertexAttribPointer
#define glViewport p_glViewport
