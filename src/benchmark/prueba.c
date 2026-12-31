// pesada.c : prueba de peor caso para la consola (Mali-400, lima, OpenGL ES 2.0, 640x480): escenarios originales tal cual (una malla = un dibujo) y agrupados, con gente animada original.
// pesada N auto [corto]  : recorre las 4 vistas de datos/vistasN.txt en cada etapa (personas y variante de dibujo), solo, sin tocar el mando, y escribe el RESUMEN.
// pesada N libre         : palanca izq. caminar, der. mirar, A/B subir/bajar, L1/R1 (o Select) = 0/4/8/16 personas, X = cambia la variante de dibujo (0 a 7), Y = vista siguiente, Start+Select salir.
// En cada vista se mide: fps en pantalla, CPU de preparar, CPU de gente, espera al entregar el cuadro, y aparte unos cuadros SIN pantalla (glFinish) para saber el tiempo real de GPU.
// El codigo es MIT. No incluye datos: salen de la copia del juego de cada quien y no se distribuyen.
#include <SDL2/SDL.h>
#include <GLES2/gl2.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static volatile int fin; static void term(int s) { (void)s; fin = 1; }
static double ms(void) { return SDL_GetPerformanceCounter() * 1000.0 / SDL_GetPerformanceFrequency(); }
static double cpums(void) { struct timespec t; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t); return t.tv_sec * 1000.0 + t.tv_nsec / 1e6; }
#define GENTE_TABLA
#include "gente2.h"
static Persona GE[MAXP];
static const char *VS = "attribute vec3 p;attribute vec2 t;attribute vec4 c;uniform mat4 M;varying vec2 u;varying vec4 l;void main(){u=t;l=c;gl_Position=M*vec4(p,1.0);}";
static const char *FS = "precision mediump float;uniform sampler2D T;uniform vec2 K;varying vec2 u;varying vec4 l;void main(){vec4 x=mix(vec4(1.0),texture2D(T,u),K.y);gl_FragColor=vec4(x.rgb*l.rgb*K.x,x.a*l.a);}"; /* el mismo que ya corre en la consola */
static const char *FD = "precision mediump float;uniform sampler2D T;uniform vec2 K;varying vec2 u;varying vec4 l;void main(){vec4 x=mix(vec4(1.0),texture2D(T,u),K.y);if(x.a*l.a<0.5)discard;gl_FragColor=vec4(x.rgb*l.rgb*K.x,1.0);}";
/* variante ligera: la luz se multiplica en los vertices y el pixel solo hace textura x color; sin discard (los recortes van con mezcla) */
static const char *VL = "attribute vec3 p;attribute vec2 t;attribute vec4 c;uniform mat4 M;uniform vec2 K;varying vec2 u;varying vec4 l;void main(){u=t;l=vec4(c.rgb*K.x,c.a);gl_Position=M*vec4(p,1.0);}";
static const char *FL = "precision mediump float;uniform sampler2D T;varying vec2 u;varying vec4 l;void main(){gl_FragColor=texture2D(T,u)*l;}";
enum { AGR = 1, ORD = 2, LIG = 4 }; static const char *NVAR[8] = { "tal cual", "agrupadas", "cerca-lejos", "agrup+orden", "ligero", "agrup+ligero", "orden+ligero", "todo junto" };
static GLuint prog(const char *v, const char *f, int *bien) { GLuint p = glCreateProgram(); const char *s[2] = { v, f }; *bien = 1;
  for (int i = 0; i < 2; i++) { GLuint h = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER); glShaderSource(h, 1, s + i, 0); glCompileShader(h); GLint ok; glGetShaderiv(h, GL_COMPILE_STATUS, &ok);
    if (!ok) { char e[400]; glGetShaderInfoLog(h, 400, 0, e); printf("sombreador: %s\n", e); *bien = 0; } glAttachShader(p, h); }
  glBindAttribLocation(p, 0, "p"); glBindAttribLocation(p, 1, "t"); glBindAttribLocation(p, 2, "c"); glLinkProgram(p); GLint ok; glGetProgramiv(p, GL_LINK_STATUS, &ok); if (!ok) *bien = 0; return p; }
static long dato(const char *arch, const char *clave) { char l[160]; long v = -1; FILE *f = fopen(arch, "r"); while (f && fgets(l, 160, f)) if (!strncmp(l, clave, strlen(clave))) { v = atol(l + strlen(clave) + 1); break; } if (f) fclose(f); return v; }
static float CR[3] = { .9f, .5f, .1f };
static void cifra(int x, int y, int d, int e) { static const unsigned char S[10] = { 0x77, 0x24, 0x5d, 0x6d, 0x2e, 0x6b, 0x7b, 0x25, 0x7f, 0x6f };
  static const int G[7][4] = { { 0, 4, 3, 1 }, { 0, 2, 1, 3 }, { 2, 2, 1, 3 }, { 0, 2, 3, 1 }, { 0, 0, 1, 3 }, { 2, 0, 1, 3 }, { 0, 0, 3, 1 } };
  for (int s = 0; s < 7; s++) if (S[d] >> s & 1) { glScissor(x + G[s][0] * e, y + G[s][1] * e, G[s][2] * e, G[s][3] * e); glClear(GL_COLOR_BUFFER_BIT); } }
static void numero(int x, int y, int v, int e) { char t[12]; int n = snprintf(t, 12, "%d", v); glEnable(GL_SCISSOR_TEST); glClearColor(CR[0], CR[1], CR[2], 1); for (int i = 0; i < n; i++) if (t[i] >= '0') cifra(x + i * 4 * e, y, t[i] - '0', e); glDisable(GL_SCISSOR_TEST); }
typedef struct { int tex, modo; unsigned primero, cuenta; float c[6]; } Grupo;
typedef struct { GLuint p; GLint M, K; } Prog;
static Grupo *G[2]; static unsigned NG[2]; static GLuint *T, bv, bi; static Prog PR[3]; static int recorte; static float nie[5], luz = 2; static int W, H;
typedef struct { unsigned tri, dib; double tp[2]; } Cuenta;
static void usa(const Prog *q, const float *M, float l) { glUseProgram(q->p); glUniformMatrix4fv(q->M, 1, 0, M); glUniform2f(q->K, l, 1); }
static void base(void) { apunta(bv); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, bi); }
static unsigned OR[2][2048], NOP[2]; static float LEJ[2048];
static float lejos(const Grupo *g, const float *c) { float s = 0; for (int e = 0; e < 3; e++) { float d = c[e] < g->c[2 * e] ? g->c[2 * e] - c[e] : c[e] > g->c[2 * e + 1] ? c[e] - g->c[2 * e + 1] : 0, m = (g->c[2 * e] + g->c[2 * e + 1]) / 2 - c[e]; s += d * d + m * m * .05f; } return s; }
/* orden de cerca a lejos de los opacos (insercion: casi ordenado de un cuadro a otro, cuesta poco). La distancia es a la caja, con algo del centro */
static void ordena(int a, const float *c) { unsigned *o = OR[a]; for (unsigned i = 0; i < NOP[a]; i++) LEJ[i] = lejos(&G[a][i], c); for (unsigned i = 1; i < NOP[a]; i++) { unsigned x = o[i]; int k = (int)i - 1; while (k >= 0 && LEJ[o[k]] > LEJ[x]) { o[k + 1] = o[k]; k--; } o[k + 1] = x; } }
/* un cuadro completo: opacos, gente, recorte, mezcla. var = suma de AGR (agrupadas por textura), ORD (opacos de cerca a lejos; la gente va primero), LIG (sombreador ligero) */
static void cuadro(const float *c, int var, int ng, double seg, Cuenta *q) { float px = c[0], py = c[1], pz = c[2], cg = cosf(c[3]), sg = sinf(c[3]), cc = cosf(c[4]), sc = sinf(c[4]), fo = 1 / tanf(.55f), as = (float)W / H, ce = 8, le = 60000, M[16];
  float D[3] = { -cg, 0, sg }, F[3] = { sg * cc, sc, cg * cc }, U[3] = { D[1] * F[2] - D[2] * F[1], D[2] * F[0] - D[0] * F[2], D[0] * F[1] - D[1] * F[0] };
  float Vm[16] = { D[0], U[0], -F[0], 0, D[1], U[1], -F[1], 0, D[2], U[2], -F[2], 0, 0, 0, 0, 1 }; Vm[12] = -(D[0] * px + D[1] * py + D[2] * pz); Vm[13] = -(U[0] * px + U[1] * py + U[2] * pz); Vm[14] = F[0] * px + F[1] * py + F[2] * pz;
  float P[16] = { fo / as, 0, 0, 0, 0, fo, 0, 0, 0, 0, (le + ce) / (ce - le), -1, 0, 0, 2 * le * ce / (ce - le), 0 };
  for (int i = 0; i < 4; i++) for (int r = 0; r < 4; r++) { M[i * 4 + r] = 0; for (int z = 0; z < 4; z++) M[i * 4 + r] += P[z * 4 + r] * Vm[i * 4 + z]; }
  glViewport(0, 0, W, H); glEnable(GL_DEPTH_TEST); glDepthMask(1); glDisable(GL_BLEND); glClearColor(nie[0], nie[1], nie[2], 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  int agr = var & AGR, B0 = var & LIG ? 2 : 0; const Prog *q0 = &PR[B0]; int conrec = recorte && !(var & LIG); if (var & ORD) ordena(agr, c);
  usa(q0, M, luz); if (ng > 0 && var & ORD) { glUniform2f(q0->K, 1.15f, 1); gente(ng, seg, c, F, q->tp); q->tri += g_tri; q->dib += g_dib; glUniform2f(q0->K, luz, 1); }
  base(); int fase = 0, act = 0, tex = -1; const Grupo *L = G[agr]; unsigned n = NG[agr];
  for (unsigned i = 0; i <= n; i++) { const Grupo *g = &L[i < NOP[agr] && var & ORD ? OR[agr][i] : i < n ? i : 0]; int m = i < n ? g->modo : 3;
    if (m != fase) { if (fase == 0 && ng > 0 && !(var & ORD)) { glUniform2f(q0->K, 1.15f, 1); gente(ng, seg, c, F, q->tp); q->tri += g_tri; q->dib += g_dib; base(); tex = -1; glUniform2f(q0->K, luz, 1); }
      fase = m; if (m == 3) break; int r = m == 2 && conrec; if (r != act) { usa(r ? &PR[1] : q0, M, luz); act = r; }
      if (m == 1 || !r) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(0); } }
    const float *b = g->c; int f = 63; for (int e = 0; e < 8 && f; e++) { float x = b[e & 1], y = b[2 + (e >> 1 & 1)], z = b[4 + (e >> 2)], X = M[0] * x + M[4] * y + M[8] * z + M[12], Y = M[1] * x + M[5] * y + M[9] * z + M[13], w = M[3] * x + M[7] * y + M[11] * z + M[15];
      if (X >= -w) f &= ~1; if (X <= w) f &= ~2; if (Y >= -w) f &= ~4; if (Y <= w) f &= ~8; if (w >= ce) f &= ~16; if (w <= nie[4]) f &= ~32; }
    if (f) continue;
    if (g->tex != tex) { tex = g->tex; glBindTexture(GL_TEXTURE_2D, T[tex]); }
    glDrawElements(GL_TRIANGLES, g->cuenta, GL_UNSIGNED_SHORT, (void *)(size_t)(g->primero * 2)); q->tri += g->cuenta / 3; q->dib++; }
  glDisable(GL_BLEND); glDepthMask(1); }
/* 16 personas en filas delante de la camara, todas dentro de la vista (sitios mios: peor caso, algunas pisan muebles). Los 4 primeros son principales de 39 huesos */
static void coloca(const float *c, float pie) { static const struct { int m, a; } Q[16] = { { 14, A_HABLA }, { 12, A_HABLA2 }, { 10, A_PARADO }, { 11, A_CAMINA }, { 5, A_FRIO }, { 2, A_MIRA }, { 8, A_HABLA }, { 6, A_CAMINA }, { 3, A_HABLA2 }, { 7, A_PARADO }, { 0, A_JUEGA }, { 9, A_MIRA }, { 4, A_FRIO }, { 1, A_CORRE }, { 5, A_HABLA }, { 13, A_FRIO } };
  float s = sinf(c[3]), k = cosf(c[3]); for (int i = 0; i < 16; i++) { float d = 250 + 95 * (i / 4), l = (i % 4 - 1.5f) * (75 + 28 * (i / 4)) + (i / 4 % 2 ? 18 : -18);
    GE[i] = (Persona){ Q[i].m, Q[i].a, c[0] + s * d - k * l, pie, c[2] + k * d + s * l, c[3] + 3.14159f + (i * 37 % 11 - 5) * .16f, 0 }; } memset(hecho, 0, sizeof hecho); }
typedef struct { float c[5]; char nom[24]; } Vista;
typedef struct { int ng, agr; } Etapa;
typedef struct { double fps, peor, prep, cal, sub, ent, cpu, gprep, gfin, marg; unsigned tri, dib; } Res;
/* pantalla final: una fila por escenario en el orden en que corrieron: numero, fps tal cual y fps optimizado, con su color. Se queda 60 s o hasta pulsar un boton */
static int final(void) { double R[6][3]; int n = 0; FILE *f = fopen("resultados.txt", "r"); double a1, a2, a3, a4; int e; while (f && n < 6 && fscanf(f, "%d %lf %lf %lf %lf", &e, &a1, &a2, &a3, &a4) == 5) { R[n][0] = e; R[n][1] = a1; R[n++][2] = a2; } if (f) fclose(f); if (!n) { printf("sin resultados\n"); return 1; }
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK)) return 1; SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_Window *w = SDL_CreateWindow("Resultados", 0, 0, 640, 480, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP); SDL_GLContext g = w ? SDL_GL_CreateContext(w) : 0; if (!g) return 1; SDL_GL_GetDrawableSize(w, &W, &H); SDL_ShowCursor(0); if (SDL_NumJoysticks() > 0) SDL_JoystickOpen(0);
  static const float C3[3][3] = { { .1f, .7f, .2f }, { .9f, .75f, .1f }, { .8f, .1f, .1f } }; CR[0] = CR[1] = CR[2] = 0; int al = H / 6; glViewport(0, 0, W, H);
  for (double t = ms(); ms() - t < 60000 && !fin; ) { SDL_Event ev; while (SDL_PollEvent(&ev)) if (ev.type == SDL_QUIT || ev.type == SDL_KEYDOWN || (ev.type == SDL_JOYBUTTONDOWN && ms() - t > 1500)) fin = 1;
    glClearColor(.08f, .08f, .1f, 1); glClear(GL_COLOR_BUFFER_BIT); for (int i = 0; i < n; i++) { int y = H - al * (i + 1); for (int k = 0; k < 2; k++) { double p = R[i][k + 1]; const float *q = C3[p >= 30 ? 0 : p >= 20 ? 1 : 2]; glEnable(GL_SCISSOR_TEST); glScissor(W * (k ? 60 : 20) / 100, y + 3, W * 38 / 100, al - 6); glClearColor(q[0], q[1], q[2], 1); glClear(GL_COLOR_BUFFER_BIT); numero(W * (k ? 72 : 32) / 100, y + al / 2 - 20, (int)(p + .5), 10); }
      CR[0] = CR[1] = CR[2] = 1; numero(W * 6 / 100, y + al / 2 - 20, i + 1, 10); CR[0] = CR[1] = CR[2] = 0; } SDL_GL_SwapWindow(w); SDL_Delay(40); }
  printf("pantalla final cerrada, error GL %x\n", glGetError()); SDL_GL_DeleteContext(g); SDL_DestroyWindow(w); SDL_Quit(); return 0; }
int main(int c, char **v) { int esc = c > 1 ? atoi(v[1]) : 1, libre = c > 2 && !strcmp(v[2], "libre"), corto = c > 3; signal(SIGTERM, term); signal(SIGINT, term); setvbuf(stdout, 0, _IOLBF, 0); static const char *NOM[7] = { "?", "departamento grande (banco 5c/2)", "departamento con pasillo (banco 85/2)", "base militar de noche (banco 1d8/2)", "cafeteria (banco 1d9/2)", "parque nevado (banco 7f/2)", "departamento de Lucas de dia (banco e3/2)" }; if (c > 1 && !strcmp(v[1], "final")) return final(); if (esc < 1 || esc > 6) esc = 1;
  char ar[64]; snprintf(ar, 64, "datos/e%d.bin", esc); FILE *f = fopen(ar, "rb"); unsigned h[6]; if (!f || fread(h, 4, 6, f) != 6 || memcmp(h, "ESC3", 4) || fread(nie, 4, 5, f) != 5) { printf("falta %s\n", ar); return 1; }
  unsigned nv = h[1], nt = h[4], ni = h[5], ti = (ni * 2 + 3) & ~3u; NG[0] = h[2]; NG[1] = h[3]; unsigned char *vb = malloc(nv * 24); unsigned short *ib = malloc(ti); G[0] = malloc((NG[0] + NG[1]) * sizeof(Grupo)); G[1] = G[0] + NG[0];
  if (fread(vb, 24, nv, f) != nv || fread(ib, 1, ti, f) != ti || fread(G[0], sizeof(Grupo), NG[0] + NG[1], f) != NG[0] + NG[1]) { printf("%s danado\n", ar); return 1; }
  static Vista V[8]; int nV = 0; snprintf(ar, 64, "datos/vistas%d.txt", esc); FILE *r = fopen(ar, "r"); while (r && nV < 8 && fscanf(r, "%f %f %f %f %f %23s", V[nV].c, V[nV].c + 1, V[nV].c + 2, V[nV].c + 3, V[nV].c + 4, V[nV].nom) == 6) nV++; if (r) fclose(r); if (!nV) { printf("falta %s\n", ar); return 1; }
  if (NG[0] > 2048 || NG[1] > 2048) return 1; for (int a = 0; a < 2; a++) for (unsigned i = 0; i < NG[a]; i++) { OR[a][i] = i; if (G[a][i].modo == 0) NOP[a] = i + 1; }
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK)) { printf("SDL: %s\n", SDL_GetError()); return 1; }
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0); SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
  SDL_Window *w = SDL_CreateWindow("Prueba pesada", 0, 0, 640, 480, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP); SDL_GLContext g = w ? SDL_GL_CreateContext(w) : 0;
  if (!g) { SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 16); if (w) SDL_DestroyWindow(w); w = SDL_CreateWindow("Prueba pesada", 0, 0, 640, 480, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP); g = w ? SDL_GL_CreateContext(w) : 0; } if (!g) { printf("ventana: %s\n", SDL_GetError()); return 1; }
  SDL_GL_GetDrawableSize(w, &W, &H); SDL_ShowCursor(0); int si = SDL_GL_SetSwapInterval(0); SDL_Joystick *j = SDL_NumJoysticks() > 0 ? SDL_JoystickOpen(0) : 0;
  printf("== ESCENARIO %d: %s ==\nGL: %s | %s | %dx%d | sin sincronia de pantalla: pedido %s, queda %d | mando %s\n", esc, NOM[esc], glGetString(GL_RENDERER), glGetString(GL_VERSION), W, H, si ? "rechazado" : "aceptado", SDL_GL_GetSwapInterval(), j ? SDL_JoystickName(j) : "no");
  double c0 = ms(); int bien[3]; for (int i = 0; i < 3; i++) { PR[i].p = prog(i == 2 ? VL : VS, i == 2 ? FL : i ? FD : FS, &bien[i]); PR[i].M = glGetUniformLocation(PR[i].p, "M"); PR[i].K = glGetUniformLocation(PR[i].p, "K"); } if (!bien[0]) return 1; if (!bien[2]) { printf("el sombreador ligero no compila: se usa el normal\n"); PR[2] = PR[0]; } recorte = bien[1]; if (!recorte) printf("sin sombreador de recorte: va con mezcla\n");
  glGenBuffers(1, &bv); glGenBuffers(1, &bi); glBindBuffer(GL_ARRAY_BUFFER, bv); glBufferData(GL_ARRAY_BUFFER, nv * 24, vb, GL_STATIC_DRAW); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, bi); glBufferData(GL_ELEMENT_ARRAY_BUFFER, ni * 2, ib, GL_STATIC_DRAW); free(vb); free(ib);
  T = calloc(nt + 1, sizeof *T); long texb = 0, genb = 0; glGenTextures(nt, T); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  for (unsigned i = 0; i < nt; i++) { unsigned d[3]; if (fread(d, 4, 3, f) != 3 || d[0] > 2048 || d[1] > 2048) { printf("textura danada\n"); return 1; } void *q = malloc(d[0] * d[1] * 2); if (fread(q, d[0] * 2, d[1], f) != d[1]) return 1;
    glBindTexture(GL_TEXTURE_2D, T[i]); glTexImage2D(GL_TEXTURE_2D, 0, d[2] ? GL_RGBA : GL_RGB, d[0], d[1], 0, d[2] ? GL_RGBA : GL_RGB, d[2] ? GL_UNSIGNED_SHORT_4_4_4_4 : GL_UNSIGNED_SHORT_5_6_5, q); glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); texb += d[0] * d[1] * 8 / 3; free(q); } fclose(f);
  if (!carga_gente("datos/gente.bin", &genb)) { printf("falta datos/gente.bin\n"); return 1; } glFinish();
  printf("[escena] %u vertices, %u mallas sueltas o %u grupos, %u texturas (%.1f MB), gente %.1f MB, cargar tardo %.0f ms | error GL %x | RSS %ld kB, MemAvailable %ld kB, SwapFree %ld kB\n", nv, NG[0], NG[1], nt, texb / 1048576., genb / 1048576., ms() - c0, glGetError(), dato("/proc/self/status", "VmRSS:"), dato("/proc/meminfo", "MemAvailable:"), dato("/proc/meminfo", "SwapFree:"));
  { static const float LU[7] = { 2, 2.4f, 2.4f, 1.1f, 2, 1.6f, 2 }; luz = LU[esc]; const char *e = getenv("PRUEBA_LUZ"); if (e) luz = atof(e); } for (int i = 0; i < 3; i++) glEnableVertexAttribArray(i); glDisable(GL_CULL_FACE);
  if (libre) { static const int CU[4] = { 0, 4, 8, 16 }; int cu = 1, agr = 0, vi = 0, ant[6] = { 0 }, cua = 0, fps = 0; float k[5]; memcpy(k, V[0].c, 20); coloca(k, k[1] - 165); double t0 = ms(), tu = t0, sp = 0, se = 0; Cuenta q = { 0 };
    while (!fin) { double a = ms(); SDL_Event e; while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)) fin = 1; float ax[4] = { 0 }; static double la; float dt = la ? (float)(a - la) / 1000 : .02f; la = a; if (dt > .1f) dt = .1f;
      if (j) { static const int B[6] = { 4, 5, 2, 3, 8, 9 }; int b[6]; for (int i = 0; i < 4; i++) { ax[i] = SDL_JoystickGetAxis(j, i) / 32768.f; if (fabsf(ax[i]) < .2f) ax[i] = 0; } for (int i = 0; i < 6; i++) b[i] = SDL_JoystickGetButton(j, B[i]); if (b[4] && b[5]) fin = 1;
        if (b[0] && !ant[0]) cu = (cu + 3) % 4; if ((b[1] && !ant[1]) || (b[4] && !ant[4])) cu = (cu + 1) % 4; if (b[2] && !ant[2]) agr = (agr + 1) % 8; if (b[3] && !ant[3]) { vi = (vi + 1) % nV; memcpy(k, V[vi].c, 20); coloca(k, k[1] - 165); } memcpy(ant, b, sizeof b); if (SDL_JoystickGetButton(j, 1)) k[1] += dt * 120; if (SDL_JoystickGetButton(j, 0)) k[1] -= dt * 120; }
      k[3] -= ax[2] * dt * 2; k[4] -= ax[3] * dt * 1.5f; k[4] = k[4] > 1.3f ? 1.3f : k[4] < -1.3f ? -1.3f : k[4]; float vel = esc == 3 || esc == 5 ? 900 : 300; k[0] += (sinf(k[3]) * -ax[1] - cosf(k[3]) * ax[0]) * dt * vel; k[2] += (cosf(k[3]) * -ax[1] + sinf(k[3]) * ax[0]) * dt * vel;
      cuadro(k, agr, CU[cu], (a - t0) / 1000, &q); numero(8, H - 48, fps, 6); double b = ms(); SDL_GL_SwapWindow(w); double d = ms(); sp += b - a; se += d - b; cua++;
      if (d - tu > 2000 || fin) { fps = (int)(cua * 1000 / (d - tu) + .5); printf("[libre] %d personas, %s | %.1f fps | preparar %.1f ms, entregar %.1f ms | %u triangulos, %u dibujos | camara %.0f %.0f %.0f %.2f %.2f\n", CU[cu], NVAR[agr], cua * 1000 / (d - tu), sp / cua, se / cua, q.tri / cua, q.dib / cua, k[0], k[1], k[2], k[3], k[4]); tu = d; cua = 0; sp = se = 0; memset(&q, 0, sizeof q); } }
  } else { static const Etapa EL[9] = { { 0, 0 }, { 4, 0 }, { 8, 0 }, { 16, 0 }, { 8, AGR }, { 8, ORD }, { 8, LIG }, { 8, 7 }, { 16, 7 } }, EC[4] = { { 8, 0 }, { 16, 0 }, { 8, 7 }, { 16, 7 } }; const Etapa *E = corto ? EC : EL; int nE = corto ? 4 : 9; static Res R[9][8]; double seg = 2500; { const char *e = getenv("PESADA_MS"); if (e) seg = atof(e); } int foto = getenv("PESADA_FOTO") ? atoi(getenv("PESADA_FOTO")) : -1, hechas = 0;
    double t0 = ms();
    for (int e = 0; e < nE && !fin; e++) { for (int i = 0; i < nV && !fin; i++) { if (foto >= 0) { i = foto % 10; e = foto / 10; } coloca(V[i].c, V[i].c[1] - 165); Res *o = &R[e][i]; memset(o, 0, sizeof *o); double ini = ms(), ta = 0, cp = 0; int n = 0; Cuenta q; float k[5]; double tprev = 0;
        /* a) con pantalla: dos tercios del tiempo; los primeros 400 ms no cuentan */
        for (int cal = 1; !fin; ) { SDL_Event ev; while (SDL_PollEvent(&ev)) if (ev.type == SDL_QUIT || (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE)) fin = 1; if (j && SDL_JoystickGetButton(j, 8) && SDL_JoystickGetButton(j, 9)) fin = 1;
          double a = ms(); if (cal && a - ini > seg * .13) { cal = 0; ta = a; cp = cpums(); tprev = a; memset(&q, 0, sizeof q); n = 0; o->prep = o->ent = 0; } if (!cal && a - ini > seg * .7 && n >= 4 && foto < 0) break;
          memcpy(k, V[i].c, 20); k[3] += .12f * sinf((float)(a - ini) / 1000 * 1.5f); if (cal) memset(&q, 0, sizeof q); cuadro(k, E[e].agr, E[e].ng, (a - t0) / 1000, &q); numero(8, H - 48, e * 10 + i + 1, 5); numero(W - 90, H - 48, E[e].ng, 5); double b = ms(); SDL_GL_SwapWindow(w); double d = ms();
          if (!cal) { o->prep += b - a; o->ent += d - b; if (d - tprev > o->peor) o->peor = d - tprev; tprev = d; n++; } }
        if (n) { double t = tprev - ta; o->fps = n * 1000 / t; o->prep /= n; o->ent /= n; o->cal = q.tp[0] / n; o->sub = q.tp[1] / n; o->tri = q.tri / n; o->dib = q.dib / n; o->cpu = (cpums() - cp) / n; }
        /* b) sin pantalla: se dibuja y se espera a la GPU con glFinish, sin entregar el cuadro */
        glFinish(); double tb = ms(); int m = 0; Cuenta z = { 0 }; while (!fin && (ms() - tb < seg * .3 || m < 3)) { double a = ms(); cuadro(k, E[e].agr, E[e].ng, (a - t0) / 1000, &z); double b = ms(); glFinish(); double d = ms(); if (m) { o->gprep += b - a; o->gfin += d - b; } m++; }
        if (m > 1) { o->gprep /= m - 1; o->gfin /= m - 1; double mx = o->gprep > o->gfin ? o->gprep : o->gfin; o->marg = 1000 / mx; }
        if (n) { hechas = e * nV + i + 1; printf("[medida] %2d personas, %-11s, vista %-10s | %.1f fps, peor cuadro %.0f ms | %u dibujos, %u triangulos | CPU preparar %.1f ms (gente: calcular %.1f, subir %.1f), CPU total del proceso %.1f ms, entregar y esperar pantalla %.1f ms | sin pantalla: CPU %.1f ms + GPU %.1f ms, techo %.0f fps\n", E[e].ng, NVAR[E[e].agr], V[i].nom, o->fps, o->peor, o->dib, o->tri, o->prep, o->cal, o->sub, o->cpu, o->ent, o->gprep, o->gfin, o->marg); } } }
    printf("\nRESUMEN escenario %d, %s\npersonas variante     fps medio  fps peor vista  dibujos max  triangulos max  CPU gente ms  CPU total ms  GPU ms(peor)  techo sin pantalla(peor)\n", esc, NOM[esc]); double dec[2] = { 0, 0 }, tec[2] = { 0, 0 };
    for (int e = 0; e < nE && e * nV + nV <= hechas; e++) { double s = 0, mi = 1e9, ge = 0, cp = 0, gp = 0, te = 1e9; unsigned dm = 0, tm = 0; const char *cual = ""; for (int i = 0; i < nV; i++) { Res *o = &R[e][i]; s += 1000 / o->fps; if (o->fps < mi) { mi = o->fps; cual = V[i].nom; } ge += (o->cal + o->sub) / nV; cp += o->cpu / nV; if (o->gfin > gp) gp = o->gfin; if (o->marg < te) te = o->marg; if (o->dib > dm) dm = o->dib; if (o->tri > tm) tm = o->tri; }
      printf("%5d    %-12s %8.1f  %6.1f %-10s %8u  %12u  %10.1f  %12.1f  %12.1f  %10.0f\n", E[e].ng, NVAR[E[e].agr], 1000 * nV / s, mi, cual, dm, tm, ge, cp, gp, te); if (E[e].ng == 8) { int z = E[e].agr ? 1 : 0; if (!z || E[e].agr == 7) { dec[z] = mi; tec[z] = te; } } }
    if (dec[0] > 0) printf("DECISION (8 personas, peor vista): tal cual %.1f fps (techo sin pantalla %.0f) = %s", dec[0], tec[0], dec[0] >= 30 ? "VERDE" : dec[0] >= 20 ? "AMARILLO" : "ROJO"); if (dec[1] > 0) printf("; todo junto %.1f fps (techo %.0f) = %s", dec[1], tec[1], dec[1] >= 30 ? "VERDE" : dec[1] >= 20 ? "AMARILLO" : "ROJO"); if (dec[0] > 0) printf("\n"); if (dec[0] > 0 && !fin) { FILE *z = fopen("resultados.txt", "a"); if (z) { fprintf(z, "%d %.1f %.1f %.0f %.0f\n", esc, dec[0], dec[1], tec[0], tec[1]); fclose(z); } } if (fin) printf("(recorrido cortado antes de acabar)\n");
    printf("variantes: tal cual = una malla del juego, un dibujo, en su orden | agrupadas = un dibujo por textura y cuarto | cerca-lejos = opacos ordenados | ligero = sombreador minimo y sin discard | todo junto = las tres\nmemoria: texturas %.1f MB, gente %.1f MB | RSS %ld kB, maximo %ld kB | MemAvailable %ld kB, SwapFree %ld kB\n", texb / 1048576., genb / 1048576., dato("/proc/self/status", "VmRSS:"), dato("/proc/self/status", "VmHWM:"), dato("/proc/meminfo", "MemAvailable:"), dato("/proc/meminfo", "SwapFree:"));
    if (dec[0] > 0 && !fin) { float R3[3][3] = { { .1f, .7f, .2f }, { .9f, .75f, .1f }, { .8f, .1f, .1f } }; double p = dec[1] > 0 ? dec[1] : dec[0]; int z = p >= 30 ? 0 : p >= 20 ? 1 : 2; for (double a = ms(); ms() - a < 3000 && !fin; ) { glClearColor(R3[z][0], R3[z][1], R3[z][2], 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); CR[0] = CR[1] = CR[2] = 0; numero(180, 160, (int)(p + .5), 36); SDL_GL_SwapWindow(w); SDL_Delay(30); } } }
  printf("cierre limpio, error GL %x\n", glGetError()); int sal = fin ? 3 : 0; SDL_GL_DeleteContext(g); SDL_DestroyWindow(w); SDL_Quit(); return sal; }
