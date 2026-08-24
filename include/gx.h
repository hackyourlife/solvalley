#ifndef __GX_H__
#define __GX_H__

#include <GL/gl.h>

GLuint	GXCompileShader(GLuint type, const char* src);
GLuint	GXCreateShader(const char* vs_src, const char* fs_src, const char* tcs_src, const char* tes_src);
void	GXDestroyShader(GLuint shader);

#endif
