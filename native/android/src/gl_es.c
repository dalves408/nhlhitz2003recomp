/* OpenGL 3.3 habits on OpenGL ES 3.2 (include/epoxy/gl.h). */
#define HITZ_GL_ES_C
#include <epoxy/gl.h>
#include <EGL/egl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int s_minor = 2, s_precise = 1;
static PFNGLTEXBUFFEREXTPROC s_tex_buffer;

int hitz_es_ready(void)
{
    GLint major = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &s_minor);
    if (major > 3 || s_minor >= 2) return 1;
    s_precise = epoxy_has_gl_extension("GL_EXT_gpu_shader5");
    if (epoxy_has_gl_extension("GL_EXT_texture_buffer")) s_tex_buffer = (PFNGLTEXBUFFEREXTPROC)eglGetProcAddress("glTexBufferEXT");
    fprintf(stderr, "[GL-ES] 3.%d: buffer textures %s, precise %s\n", s_minor, s_tex_buffer ? "yes" : "no", s_precise ? "yes" : "no");
    return s_tex_buffer != NULL;
}

void hitz_es_TexBuffer(GLenum target, GLenum format, GLuint buffer)
{
    if (s_tex_buffer) s_tex_buffer(target, format, buffer);
    else glTexBuffer(target, format, buffer);
}

void hitz_es_TexBufferRange(GLenum target, GLenum format, GLuint buffer, GLintptr at, GLsizeiptr n)
{
    if (s_tex_buffer) {
        static PFNGLTEXBUFFERRANGEEXTPROC range;
        if (!range) range = (PFNGLTEXBUFFERRANGEEXTPROC)eglGetProcAddress("glTexBufferRangeEXT");
        range(target, format, buffer, at, n);
    } else glTexBufferRange(target, format, buffer, at, n);
}

unsigned char *hitz_es_ring_storage(GLenum target, GLsizeiptr n)
{
    const GLbitfield f = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
    PFNGLBUFFERSTORAGEEXTPROC storage = epoxy_has_gl_extension("GL_EXT_buffer_storage")
        ? (PFNGLBUFFERSTORAGEEXTPROC)eglGetProcAddress("glBufferStorageEXT") : NULL;
    unsigned char *p = NULL;
    if (storage) {
        storage(target, n, NULL, f);
        p = glMapBufferRange(target, 0, n, f);
        if (!p) {                                       /* the storage is fixed now: start again with a plain buffer */
            GLuint b;
            while (glGetError()) { }
            glGetIntegerv(0x8C2A /* GL_TEXTURE_BUFFER_BINDING */, (GLint *)&b);
            glDeleteBuffers(1, &b); glBindBuffer(target, b);
        }
    }
    if (!p) glBufferData(target, n, NULL, GL_DYNAMIC_DRAW);
    return p;
}

int epoxy_gl_version(void) { return 32; }

int epoxy_has_gl_extension(const char *name)
{
    GLint n = 0, i;
    glGetIntegerv(GL_NUM_EXTENSIONS, &n);
    for (i = 0; i < n; i++) {
        const char *e = (const char *)glGetStringi(GL_EXTENSIONS, (GLuint)i);
        if (e && !strcmp(e, name)) return 1;
    }
    return 0;
}

/* The desktop's "#version 330" or "430" line becomes ES 3.2's, with full precision as the desktop always has. */
void hitz_es_ShaderSource(GLuint shader, GLsizei n, const GLchar *const *text, const GLint *len)
{
    char head[400];
    int headlen = snprintf(head, sizeof head, "%s#define HITZ_GLES 1\n%sprecision highp float;\nprecision highp int;\n"
        "precision highp sampler2D;\nprecision highp usamplerBuffer;\n",
        s_minor >= 2 ? "#version 320 es\n" : s_precise ? "#version 310 es\n#extension GL_EXT_texture_buffer : require\n"
            "#extension GL_EXT_gpu_shader5 : require\n" : "#version 310 es\n#extension GL_EXT_texture_buffer : require\n",
        s_precise ? "" : "#define precise\n");
    const GLchar *parts[9];
    GLint lens[9];
    const char *first = text[0], *end;
    size_t flen = len && len[0] >= 0 ? (size_t)len[0] : strlen(first);
    GLsizei i;
    if (n > 8 || flen < 8 || memcmp(first, "#version", 8) || !(end = memchr(first, '\n', flen))) {
        glShaderSource(shader, n, text, len);
        return;
    }
    end++;
    parts[0] = head; lens[0] = headlen;
    parts[1] = end; lens[1] = (GLint)(flen - (size_t)(end - first));
    for (i = 1; i < n; i++) { parts[i + 1] = text[i]; lens[i + 1] = len && len[i] >= 0 ? len[i] : (GLint)strlen(text[i]); }
    glShaderSource(shader, n + 1, parts, lens);
}

/* ES has no BGRA upload into RGBA8: the bytes go up as they are and the texture's swizzle puts red and blue back.
 * A texture given other data later gets its plain order again. */
void hitz_es_TexImage2D(GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLint border, GLenum format,
                        GLenum type, const void *pixels)
{
    int bgra = format == GL_BGRA_EXT;
    if (bgra) format = GL_RGBA;
    if (internal == GL_RGB565) format = GL_RGB;         /* a render target's empty storage */
    glTexImage2D(target, level, internal, w, h, border, format, type, pixels);
    if (!level && target == GL_TEXTURE_2D && internal == GL_RGBA8) {
        glTexParameteri(target, GL_TEXTURE_SWIZZLE_R, bgra ? GL_BLUE : GL_RED);
        glTexParameteri(target, GL_TEXTURE_SWIZZLE_B, bgra ? GL_RED : GL_BLUE);
    }
}

void hitz_es_ReadPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void *pixels)
{
    if (format != GL_BGRA_EXT) { glReadPixels(x, y, w, h, format, type, pixels); return; }
    glReadPixels(x, y, w, h, GL_RGBA, type, pixels);
    for (size_t i = 0, n = (size_t)w * (size_t)h; i < n; i++) {
        uint8_t *p = (uint8_t *)pixels + i * 4, r = p[0];
        p[0] = p[2]; p[2] = r;
    }
}

void hitz_es_GetBufferSubData(GLenum target, GLintptr at, GLsizeiptr n, void *to)
{
    void *p = glMapBufferRange(target, at, n, GL_MAP_READ_BIT);
    if (p) { memcpy(to, p, (size_t)n); glUnmapBuffer(target); }
}
