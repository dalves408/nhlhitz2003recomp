/* Stands in for libepoxy on Android: OpenGL ES 3.2 under the names the OpenGL 3.3 renderer uses (android/src/gl_es.c).
 * Desktop-only habits are translated here, so backend_gl.c and its parts stay the same source on Linux and Android. */
#ifndef HITZ_EPOXY_ES_H
#define HITZ_EPOXY_ES_H
#include <GLES3/gl32.h>
#include <GLES2/gl2ext.h>
#include <stddef.h>
#define HITZ_GLES 1
#ifndef APIENTRY
#define APIENTRY GL_APIENTRY
#endif
#ifndef GL_BGRA
#define GL_BGRA GL_BGRA_EXT
#endif
#ifndef GL_COMPRESSED_RGBA_BPTC_UNORM
#define GL_COMPRESSED_RGBA_BPTC_UNORM GL_COMPRESSED_RGBA_BPTC_UNORM_EXT
#endif
#define GL_CLIENT_STORAGE_BIT 0x0200
#define GL_MAP_PERSISTENT_BIT 0x0040
#define GL_MAP_COHERENT_BIT 0x0080
int  hitz_es_ready(void);                               /* after the context: what an ES 3.1 driver adds to reach what we use */
void hitz_es_TexBuffer(GLenum target, GLenum format, GLuint buffer);
void hitz_es_TexBufferRange(GLenum target, GLenum format, GLuint buffer, GLintptr at, GLsizeiptr n);
unsigned char *hitz_es_ring_storage(GLenum target, GLsizeiptr n);   /* always mapped, or NULL: map it per write */
int  epoxy_gl_version(void);                            /* 32: extensions decide, never the desktop's numbers */
int  epoxy_has_gl_extension(const char *name);
void hitz_es_ShaderSource(GLuint shader, GLsizei n, const GLchar *const *text, const GLint *len);
void hitz_es_TexImage2D(GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLint border, GLenum format,
                        GLenum type, const void *pixels);
void hitz_es_ReadPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void *pixels);
void hitz_es_GetBufferSubData(GLenum target, GLintptr at, GLsizeiptr n, void *to);
#ifndef HITZ_GL_ES_C
#define glShaderSource hitz_es_ShaderSource
#define glTexImage2D hitz_es_TexImage2D
#define glTexBuffer hitz_es_TexBuffer
#define glReadPixels hitz_es_ReadPixels
#define glGetBufferSubData hitz_es_GetBufferSubData
#define glClearDepth(d) glClearDepthf((GLfloat)(d))
#define glBufferStorage(t, n, p, f) ((void)0)           /* persistent vertex streaming is a desktop option, off here */
#endif
#endif
