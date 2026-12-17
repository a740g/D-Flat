/* gl_render.c — OpenGL 3.3 core backend for the D-Flat text renderer.
  
   The VGA cell grid remains the canonical framebuffer. Each frame the
   {character, attribute} cells are packed into an RGBA texture and drawn
   with a single fullscreen triangle; a fragment shader maps pixels back
   to cells, looks up the 16-color palette, and samples an 8x16 glyph
   atlas built from the embedded VGA font. All windowing/clipping logic
   stays in software — the GPU only rasterizes.

   No GL headers are used: entry points are loaded through
   RGFW_getProcAddress_OpenGL so no loader library or platform GL SDK
   is required. If anything fails during init the caller falls back to
   the software rasterizer. */

#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

/* Declarations only: RGFW is implemented in vga_emu.c; plain prototypes
   avoid C99 inline-declaration warnings. */
#define RGFWDEF
#include "RGFW.h"
#include "vga_emu.h"
#include "gl_render.h"

#define APIENTRY

/* ---- minimal GL types/constants (core profile 3.3) ---- */

typedef unsigned int   GLenum;
typedef int            GLint;
typedef unsigned int   GLuint;
typedef int            GLsizei;
typedef unsigned char  GLboolean;
typedef char           GLchar;
typedef float          GLfloat;
typedef unsigned int   GLbitfield;
typedef ptrdiff_t      GLsizeiptr;
typedef ptrdiff_t      GLintptr;
typedef void           GLvoid;

#define GL_RED                0x1903
#define GL_RGB                0x1907
#define GL_RGBA               0x1908
#define GL_UNSIGNED_BYTE      0x1401
#define GL_TEXTURE_2D         0x0DE1
#define GL_TEXTURE0           0x84C0
#define GL_TEXTURE1           0x84C1
#define GL_TEXTURE2           0x84C2
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S     0x2802
#define GL_TEXTURE_WRAP_T     0x2803
#define GL_NEAREST            0x2600
#define GL_CLAMP_TO_EDGE      0x812F
#define GL_UNPACK_ALIGNMENT   0x0CF5
#define GL_UNPACK_ROW_LENGTH  0x0CF2
#define GL_VERTEX_SHADER      0x8B31
#define GL_FRAGMENT_SHADER    0x8B30
#define GL_COMPILE_STATUS     0x8B81
#define GL_LINK_STATUS        0x8B82
#define GL_INFO_LOG_LENGTH    0x8B84
#define GL_TRIANGLES          0x0004
#define GL_FRAMEBUFFER        0x8D40
#define GL_DITHER             0x0D34

/* ---- GL entry points ---- */

typedef void  (APIENTRY *PFNGLGENVERTEXARRAYSPROC)(GLsizei, GLuint *);
typedef void  (APIENTRY *PFNGLBINDVERTEXARRAYPROC)(GLuint);
typedef void  (APIENTRY *PFNGLGENTEXTURESPROC)(GLsizei, GLuint *);
typedef void  (APIENTRY *PFNGLBINDTEXTUREPROC)(GLenum, GLuint);
typedef void  (APIENTRY *PFNGLTEXIMAGE2DPROC)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const GLvoid *);
typedef void  (APIENTRY *PFNGLTEXSUBIMAGE2DPROC)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const GLvoid *);
typedef void  (APIENTRY *PFNGLTEXPARAMETERIPROC)(GLenum, GLenum, GLint);
typedef void  (APIENTRY *PFNGLPIXELSTOREIPROC)(GLenum, GLint);
typedef void  (APIENTRY *PFNGLACTIVETEXTUREPROC)(GLenum);
typedef GLuint(APIENTRY *PFNGLCREATESHADERPROC)(GLenum);
typedef void  (APIENTRY *PFNGLSHADERSOURCEPROC)(GLuint, GLsizei, const GLchar *const *, const GLint *);
typedef void  (APIENTRY *PFNGLCOMPILESHADERPROC)(GLuint);
typedef void  (APIENTRY *PFNGLGETSHADERIVPROC)(GLuint, GLenum, GLint *);
typedef void  (APIENTRY *PFNGLGETSHADERINFOLOGPROC)(GLuint, GLsizei, GLsizei *, GLchar *);
typedef GLuint(APIENTRY *PFNGLCREATEPROGRAMPROC)(void);
typedef void  (APIENTRY *PFNGLATTACHSHADERPROC)(GLuint, GLuint);
typedef void  (APIENTRY *PFNGLLINKPROGRAMPROC)(GLuint);
typedef void  (APIENTRY *PFNGLGETPROGRAMIVPROC)(GLuint, GLenum, GLint *);
typedef void  (APIENTRY *PFNGLGETPROGRAMINFOLOGPROC)(GLuint, GLsizei, GLsizei *, GLchar *);
typedef void  (APIENTRY *PFNGLUSEPROGRAMPROC)(GLuint);
typedef GLint (APIENTRY *PFNGLGETUNIFORMLOCATIONPROC)(GLuint, const GLchar *);
typedef void  (APIENTRY *PFNGLUNIFORM1IPROC)(GLint, GLint);
typedef void  (APIENTRY *PFNGLUNIFORM1FPROC)(GLint, GLfloat);
typedef void  (APIENTRY *PFNGLUNIFORM2FPROC)(GLint, GLfloat, GLfloat);
typedef void  (APIENTRY *PFNGLUNIFORM3FVPROC)(GLint, GLsizei, const GLfloat *);
typedef void  (APIENTRY *PFNGLUNIFORM4IVPROC)(GLint, GLsizei, const GLint *);
typedef void  (APIENTRY *PFNGLVIEWPORTPROC)(GLint, GLint, GLsizei, GLsizei);
typedef void  (APIENTRY *PFNGLCLEARCOLORPROC)(GLfloat, GLfloat, GLfloat, GLfloat);
typedef void  (APIENTRY *PFNGLCLEARPROC)(GLbitfield);
typedef void  (APIENTRY *PFNGLDRAWAREARRAYSPROC)(GLenum, GLint, GLsizei);
typedef GLenum(APIENTRY *PFNGLGETERRORPROC)(void);
typedef void  (APIENTRY *PFNGLDISABLEPROC)(GLenum);
typedef void  (APIENTRY *PFNGLENABLEPROC)(GLenum);

static struct {
	PFNGLGENVERTEXARRAYSPROC     GenVertexArrays;
	PFNGLBINDVERTEXARRAYPROC     BindVertexArray;
	PFNGLGENTEXTURESPROC         GenTextures;
	PFNGLBINDTEXTUREPROC         BindTexture;
	PFNGLTEXIMAGE2DPROC          TexImage2D;
	PFNGLTEXSUBIMAGE2DPROC       TexSubImage2D;
	PFNGLTEXPARAMETERIPROC       TexParameteri;
	PFNGLPIXELSTOREIPROC         PixelStorei;
	PFNGLACTIVETEXTUREPROC       ActiveTexture;
	PFNGLCREATESHADERPROC        CreateShader;
	PFNGLSHADERSOURCEPROC        ShaderSource;
	PFNGLCOMPILESHADERPROC       CompileShader;
	PFNGLGETSHADERIVPROC         GetShaderiv;
	PFNGLGETSHADERINFOLOGPROC    GetShaderInfoLog;
	PFNGLCREATEPROGRAMPROC       CreateProgram;
	PFNGLATTACHSHADERPROC        AttachShader;
	PFNGLLINKPROGRAMPROC         LinkProgram;
	PFNGLGETPROGRAMIVPROC        GetProgramiv;
	PFNGLGETPROGRAMINFOLOGPROC   GetProgramInfoLog;
	PFNGLUSEPROGRAMPROC          UseProgram;
	PFNGLGETUNIFORMLOCATIONPROC  GetUniformLocation;
	PFNGLUNIFORM1IPROC           Uniform1i;
	PFNGLUNIFORM1FPROC           Uniform1f;
	PFNGLUNIFORM2FPROC           Uniform2f;
	PFNGLUNIFORM3FVPROC          Uniform3fv;
	PFNGLUNIFORM4IVPROC          Uniform4iv;
	PFNGLVIEWPORTPROC            Viewport;
	PFNGLCLEARCOLORPROC          ClearColor;
	PFNGLCLEARPROC               Clear;
	PFNGLDRAWAREARRAYSPROC       DrawArrays;
	PFNGLGETERRORPROC            GetError;
	PFNGLDISABLEPROC             Disable;
	PFNGLENABLEPROC              Enable;
} gl;

static RGFW_window *gl_window;
static GLuint gl_program, gl_vao;
static GLuint gl_cell_tex, gl_atlas_tex, gl_pal_tex;
static GLsizei gl_tex_w, gl_tex_h;      /* allocated cell-texture size */
static uint8_t *gl_pack;                /* cols*rows*4 staging buffer */
static size_t   gl_pack_cap;
static bool     gl_ready;

/* uniform locations */
static GLint u_cellTex, u_atlasTex, u_palTex;
static GLint u_gridSize, u_cellPx, u_origin, u_viewSize;
static GLint u_cursor, u_cursorRect;

static void *glproc(const char *name)
{
	return (void *)RGFW_getProcAddress_OpenGL(name);
}

#define LOAD_PROC(field, name) do { \
	gl.field = (__typeof__(gl.field))glproc(name); \
	if (!gl.field) return false; \
} while (0)

static bool load_procs(void)
{
	LOAD_PROC(GenVertexArrays,     "glGenVertexArrays");
	LOAD_PROC(BindVertexArray,     "glBindVertexArray");
	LOAD_PROC(GenTextures,         "glGenTextures");
	LOAD_PROC(BindTexture,         "glBindTexture");
	LOAD_PROC(TexImage2D,          "glTexImage2D");
	LOAD_PROC(TexSubImage2D,       "glTexSubImage2D");
	LOAD_PROC(TexParameteri,       "glTexParameteri");
	LOAD_PROC(PixelStorei,         "glPixelStorei");
	LOAD_PROC(ActiveTexture,       "glActiveTexture");
	LOAD_PROC(CreateShader,        "glCreateShader");
	LOAD_PROC(ShaderSource,        "glShaderSource");
	LOAD_PROC(CompileShader,       "glCompileShader");
	LOAD_PROC(GetShaderiv,         "glGetShaderiv");
	LOAD_PROC(GetShaderInfoLog,    "glGetShaderInfoLog");
	LOAD_PROC(CreateProgram,       "glCreateProgram");
	LOAD_PROC(AttachShader,        "glAttachShader");
	LOAD_PROC(LinkProgram,         "glLinkProgram");
	LOAD_PROC(GetProgramiv,        "glGetProgramiv");
	LOAD_PROC(GetProgramInfoLog,   "glGetProgramInfoLog");
	LOAD_PROC(UseProgram,          "glUseProgram");
	LOAD_PROC(GetUniformLocation,  "glGetUniformLocation");
	LOAD_PROC(Uniform1i,           "glUniform1i");
	LOAD_PROC(Uniform1f,           "glUniform1f");
	LOAD_PROC(Uniform2f,           "glUniform2f");
	LOAD_PROC(Uniform3fv,          "glUniform3fv");
	LOAD_PROC(Uniform4iv,          "glUniform4iv");
	LOAD_PROC(Viewport,            "glViewport");
	LOAD_PROC(ClearColor,          "glClearColor");
	LOAD_PROC(Clear,               "glClear");
	LOAD_PROC(DrawArrays,          "glDrawArrays");
	LOAD_PROC(GetError,            "glGetError");
	LOAD_PROC(Disable,             "glDisable");
	LOAD_PROC(Enable,              "glEnable");
	return true;
}

/* ---- shaders ---- */

static const char *VS_SRC =
	"#version 330 core\n"
	"void main() {\n"
	"	vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
	"	gl_Position = vec4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);\n"
	"}\n";

static const char *FS_SRC =
	"#version 330 core\n"
	"uniform sampler2D cellTex;\n"
	"uniform sampler2D atlasTex;\n"
	"uniform sampler2D palTex;\n"
	"uniform vec2   gridSize;\n"
	"uniform vec2   cellPx;\n"
	"uniform vec2   origin;\n"
	"uniform vec2   viewSize;\n"
	"uniform ivec4  cursor;\n"          /* row, col, visible, blink-on */
	"uniform ivec4  cursorRect;\n"      /* shape rect in font px */
	"out vec4 fragColor;\n"
	"void main() {\n"
	"	vec2 pos = vec2(gl_FragCoord.x, viewSize.y - gl_FragCoord.y);\n"
	"	vec2 lp = pos - origin;\n"
	"	if (lp.x < 0.0 || lp.y < 0.0 || lp.x >= cellPx.x * gridSize.x ||\n"
	"	    lp.y >= cellPx.y * gridSize.y) {\n"
	"		fragColor = vec4(0.0, 0.0, 0.0, 1.0);\n"
	"		return;\n"
	"	}\n"
	"	ivec2 cell = ivec2(lp / cellPx);\n"
	"	vec4 ca = texelFetch(cellTex, cell, 0);\n"
	"	int ch = int(ca.r * 255.0 + 0.5);\n"
	"	int attr = int(ca.g * 255.0 + 0.5);\n"
	"	int fg = attr & 15;\n"
	"	int bg = (attr >> 4) & 15;\n"
	"	vec3 fgc = texelFetch(palTex, ivec2(fg, 0), 0).rgb;\n"
	"	vec3 bgc = texelFetch(palTex, ivec2(bg, 0), 0).rgb;\n"
	/* font pixel inside the 8x16 glyph */
	"	vec2 fp = lp - vec2(cell) * cellPx;\n"
	"	vec2 gscale = cellPx / vec2(8.0, 16.0);\n"
	"	ivec2 gpx = ivec2(fp / gscale);\n"
	"	gpx = clamp(gpx, ivec2(0), ivec2(7, 15));\n"
	"	ivec2 go = ivec2(ch % 16, ch / 16) * ivec2(8, 16);\n"
	"	float cov = texelFetch(atlasTex, go + gpx, 0).r;\n"
	"	vec3 col = cov > 0.5 ? fgc : bgc;\n"
	/* cursor: shape rect inside the cursor's cell (font px units) */
	"	if (cursor.z != 0 && cursor.w != 0 && cell.x == cursor.y && cell.y == cursor.x &&\n"
	"	    gpx.x >= cursorRect.x && gpx.x < cursorRect.y &&\n"
	"	    gpx.y >= cursorRect.z && gpx.y < cursorRect.w) {\n"
	"		col = vec3(1.0);\n"
	"	}\n"
	"	fragColor = vec4(col, 1.0);\n"
	"}\n";

static GLuint compile_shader(GLenum type, const char *src, const char *tag)
{
	GLuint sh = gl.CreateShader(type);
	const GLchar *p = src;
	GLint len = (GLint)strlen(src);
	if (!sh) return 0;
	gl.ShaderSource(sh, 1, &p, &len);
	gl.CompileShader(sh);
	GLint ok = 0;
	gl.GetShaderiv(sh, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[1024];
		GLsizei n = 0;
		gl.GetShaderInfoLog(sh, sizeof(log) - 1, &n, log);
		log[n < (GLsizei)sizeof(log) ? n : (GLsizei)sizeof(log) - 1] = 0;
		fprintf(stderr, "gl_render: %s shader failed: %s\n", tag, log);
		return 0;
	}
	return sh;
}

static bool build_program(void)
{
	GLuint vs = compile_shader(GL_VERTEX_SHADER, VS_SRC, "vertex");
	GLuint fs = compile_shader(GL_FRAGMENT_SHADER, FS_SRC, "fragment");
	if (!vs || !fs) return false;
	gl_program = gl.CreateProgram();
	gl.AttachShader(gl_program, vs);
	gl.AttachShader(gl_program, fs);
	gl.LinkProgram(gl_program);
	GLint ok = 0;
	gl.GetProgramiv(gl_program, GL_LINK_STATUS, &ok);
	if (!ok) {
		char log[1024];
		GLsizei n = 0;
		gl.GetProgramInfoLog(gl_program, sizeof(log) - 1, &n, log);
		log[n < (GLsizei)sizeof(log) ? n : (GLsizei)sizeof(log) - 1] = 0;
		fprintf(stderr, "gl_render: program link failed: %s\n", log);
		return false;
	}
	gl.UseProgram(gl_program);
	u_cellTex   = gl.GetUniformLocation(gl_program, "cellTex");
	u_atlasTex  = gl.GetUniformLocation(gl_program, "atlasTex");
	u_palTex    = gl.GetUniformLocation(gl_program, "palTex");
	u_gridSize  = gl.GetUniformLocation(gl_program, "gridSize");
	u_cellPx    = gl.GetUniformLocation(gl_program, "cellPx");
	u_origin    = gl.GetUniformLocation(gl_program, "origin");
	u_viewSize  = gl.GetUniformLocation(gl_program, "viewSize");
	u_cursor    = gl.GetUniformLocation(gl_program, "cursor");
	u_cursorRect = gl.GetUniformLocation(gl_program, "cursorRect");
	gl.Uniform1i(u_cellTex,  0);
	gl.Uniform1i(u_atlasTex, 1);
	gl.Uniform1i(u_palTex,   2);
	return true;
}

/* Build the 128x256 R8 glyph atlas from the embedded 8x16 VGA font. */
static bool build_atlas(const uint8_t *font)
{
	uint8_t atlas[128 * 256];
	memset(atlas, 0, sizeof(atlas));
	for (int ch = 0; ch < 256; ch++) {
		const uint8_t *glyph = font + ch * 16;
		int gx = (ch % 16) * 8, gy = (ch / 16) * 16;
		for (int fy = 0; fy < 16; fy++) {
			uint8_t bits = glyph[fy];
			for (int fx = 0; fx < 8; fx++) {
				if (bits & (0x80 >> fx))
					atlas[(gy + fy) * 128 + gx + fx] = 255;
			}
		}
	}
	gl.GenTextures(1, &gl_atlas_tex);
	gl.ActiveTexture(GL_TEXTURE1);
	gl.BindTexture(GL_TEXTURE_2D, gl_atlas_tex);
	gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RED, 128, 256, 0, GL_RED, GL_UNSIGNED_BYTE, atlas);
	gl.ActiveTexture(GL_TEXTURE0);
	return true;
}

static bool build_palette_tex(const uint8_t rgb[16][3])
{
	gl.GenTextures(1, &gl_pal_tex);
	gl.ActiveTexture(GL_TEXTURE2);
	gl.BindTexture(GL_TEXTURE_2D, gl_pal_tex);
	gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 16, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb);
	gl.ActiveTexture(GL_TEXTURE0);
	return true;
}

bool gl_render_init(RGFW_window *win)
{
	if (gl_ready) return true;
	if (!win || !RGFW_window_getContext_OpenGL(win)) return false;

	gl_window = win;
	RGFW_window_makeCurrentContext_OpenGL(win);

	if (!load_procs()) return false;

	gl.PixelStorei(GL_UNPACK_ALIGNMENT, 1);
	gl.PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	gl.Disable(GL_DITHER);

	if (!build_program()) return false;
	if (!build_atlas(vga_font_data())) return false;
	{
		uint8_t pal[16][3];
		vga_palette_rgb(pal);
		if (!build_palette_tex(pal)) return false;
	}

	gl.GenTextures(1, &gl_cell_tex);
	gl.BindTexture(GL_TEXTURE_2D, gl_cell_tex);
	gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	gl.GenVertexArrays(1, &gl_vao);
	gl.BindVertexArray(gl_vao);

	gl_tex_w = gl_tex_h = 0;
	gl_ready = true;
	return true;
}

static void ensure_cell_texture(GLsizei w, GLsizei h)
{
	if (w == gl_tex_w && h == gl_tex_h) return;
	gl_tex_w = w; gl_tex_h = h;
	gl.BindTexture(GL_TEXTURE_2D, gl_cell_tex);
	gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
}

static bool pack_cells(const VGA_TextMode *vga)
{
	uint16_t w = vga->width, h = vga->height;
	size_t need = (size_t)w * h * 4;
	if (need > gl_pack_cap) {
		uint8_t *nb = realloc(gl_pack, need);
		if (!nb) return false;
		gl_pack = nb; gl_pack_cap = need;
	}
	const VGA_Cell *cells = vga->buffer;
	uint8_t *p = gl_pack;
	for (size_t i = 0, n = (size_t)w * h; i < n; i++, p += 4) {
		p[0] = cells[i].character;
		p[1] = cells[i].attribute;
		p[2] = 0;
		p[3] = 255;
	}
	return true;
}

void gl_render_frame(const VGA_Renderer *r)
{
	if (!gl_ready || !r) return;
	const VGA_TextMode *vga = &r->vga_state;
	if (!vga->buffer) return;

	i32 pw = 0, ph = 0;
	RGFW_window_getSizeInPixels(gl_window, &pw, &ph);
	if (pw <= 0 || ph <= 0) return;

	/* integer cell scale that keeps glyph pixels square (same rule as
	   update_render_metrics, but in device pixels for HiDPI); the
	   layout cell pitch is 8*zoom x 16*zoom and zoom folds into the
	   effective scale, mirroring render_scale on the CPU side */
	int z = r->zoom;
	if (z < 1) z = 1;
	int sx = pw / (vga->width * 8 * z);
	int sy = ph / (vga->height * 16 * z);
	int sb = sx < sy ? sx : sy;
	if (sb < 1) sb = 1;
	int s = sb * z;
	int grid_w = vga->width * 8 * s;
	int grid_h = vga->height * 16 * s;
	float ox = (pw - grid_w) * 0.5f;
	float oy = (ph - grid_h) * 0.5f;
	float cw = 8.0f * s, chh = 16.0f * s;

	if (!pack_cells(vga)) return;
	ensure_cell_texture((GLsizei)vga->width, (GLsizei)vga->height);
	gl.BindTexture(GL_TEXTURE_2D, gl_cell_tex);
	gl.ActiveTexture(GL_TEXTURE0);
	gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, (GLsizei)vga->width, (GLsizei)vga->height,
	                 GL_RGBA, GL_UNSIGNED_BYTE, gl_pack);

	gl.Viewport(0, 0, pw, ph);
	gl.ClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	gl.Clear(GL_FRAMEBUFFER);

	gl.UseProgram(gl_program);
	gl.Uniform2f(u_gridSize, (GLfloat)vga->width, (GLfloat)vga->height);
	gl.Uniform2f(u_cellPx, cw, chh);
	gl.Uniform2f(u_origin, ox, oy);
	gl.Uniform2f(u_viewSize, (GLfloat)pw, (GLfloat)ph);
	gl.ActiveTexture(GL_TEXTURE1);
	gl.BindTexture(GL_TEXTURE_2D, gl_atlas_tex);
	gl.ActiveTexture(GL_TEXTURE2);
	gl.BindTexture(GL_TEXTURE_2D, gl_pal_tex);
	gl.ActiveTexture(GL_TEXTURE0);
	gl.BindTexture(GL_TEXTURE_2D, gl_cell_tex);
	{
		GLint cur[4] = {
			(GLint)vga->cursor_row,
			(GLint)vga->cursor_col,
			vga->cursor_visible ? 1 : 0,
			(vga->cursor_visible && vga->cursor_blink) ? 1 : 0
		};
		GLint crect[4] = {
			(GLint)vga->cursor_x0, (GLint)vga->cursor_x1,
			(GLint)vga->cursor_y0, (GLint)vga->cursor_y1
		};
		gl.Uniform4iv(u_cursor, 1, cur);
		gl.Uniform4iv(u_cursorRect, 1, crect);
	}
	gl.BindVertexArray(gl_vao);
	gl.DrawArrays(GL_TRIANGLES, 0, 3);

	RGFW_window_swapBuffers_OpenGL(gl_window);
}

void gl_render_shutdown(void)
{
	if (!gl_ready) return;
	free(gl_pack);
	gl_pack = NULL; gl_pack_cap = 0;
	gl_ready = false;
	gl_window = NULL;
	gl_tex_w = gl_tex_h = 0;
	/* GL objects are released implicitly with the context */
}

bool gl_render_active(void)
{
	return gl_ready;
}

void gl_palette_update(int idx, uint8_t r, uint8_t g, uint8_t b)
{
	uint8_t rgb[3];
	if (!gl_ready || gl_pal_tex == 0 || idx < 0 || idx >= 16)
		return;
	rgb[0] = r; rgb[1] = g; rgb[2] = b;
	gl.ActiveTexture(GL_TEXTURE2);
	gl.BindTexture(GL_TEXTURE_2D, gl_pal_tex);
	gl.TexSubImage2D(GL_TEXTURE_2D, 0, idx, 0, 1, 1, GL_RGB,
	                 GL_UNSIGNED_BYTE, rgb);
	gl.ActiveTexture(GL_TEXTURE0);
}
