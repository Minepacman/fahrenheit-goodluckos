// gente2.h : figurantes con el esqueleto, la piel y las animaciones ORIGINALES del juego (datos/gente.bin, formato GEN3, ver herr/exporta_gente.py).
// La piel se calcula en CPU con NEON y sale en el formato de 24 bytes de la escena: mismo sombreador. Codigo MIT; los datos no se incluyen.
// Uso: carga_gente("datos/gente.bin", &bytes) una vez; cada cuadro gente(n, t, camara[3], frente[3], tp). La tabla de personas es GE[] (se puede cambiar con GENTE_TABLA).
#include <arm_neon.h>
#define NH 40      /* maximo de huesos: figurantes 21, principales 39 */
#define MAXP 24
#define MAXM 16
#define MAXT 24
#define MAXE 12
enum { A_PARADO, A_CAMINA, A_FRIO, A_SENTADO, A_SENTADO2, A_AGACHADO, A_JUEGA, A_CORRE, A_MIRA, A_HABLA, A_HABLA2, A_JUEGA2, A_AGACHADO2, NANIM };
typedef struct { float p[3], n[3], uv[2]; unsigned char b[4]; float w; } Vr;      /* 40 bytes, en reposo */
typedef struct { float p[3], uv[2]; unsigned char c[4]; } Vs;                      /* 24 bytes, igual que la escena */
typedef struct { unsigned nv, ni, ng, esq; float alt; Vr *v; unsigned (*g)[3]; GLuint bi; } Modelo;
typedef struct { unsigned nm; float ciclo, avance; unsigned modo; float *m; } Anim; /* nm muestras x NH x 12 flotantes */
typedef struct { float m[16]; } M4; /* columnas */
typedef struct { int m, a; float x, y, z, g, largo; } Persona;  /* modelo, animacion, sitio, giro (0 = mira a +z), largo del paseo (ida y vuelta con media vuelta de radio 60) */
static Modelo MO[MAXM]; static Anim AN[MAXE][NANIM]; static unsigned nmod, NHE[MAXE]; static GLuint TG[MAXT], BG[MAXP]; static Vs *listo; static unsigned char hecho[MAXP]; static unsigned cuadro_g;
static unsigned g_calc, g_dib, g_tri; /* ultimo cuadro: personas recalculadas, dibujos y triangulos de gente */
static float g_nada; static float g_ver = 1e9f; /* g_ver: mas lejos que esto (la niebla) no se calcula ni se dibuja */
#ifndef GENTE_SUELO
#define GENTE_SUELO(x, z, y) (y)   /* altura del suelo en (x, z); y = la de la tabla */
#endif
 /* cuantas personas se recalcularon y se dibujaron en el ultimo cuadro */
#ifdef GENTE_TABLA
static Persona GE[MAXP]; /* prueba pesada: se recoloca en cada vista. La define quien incluye este archivo, despues del #include */
#else
/* modelos: 0-1 ninos, 2-4 adultos (talla 152), 5-9 adultos (talla 158). Sitios elegidos para la prueba, no son los del juego */
static const Persona GE[MAXP] = {
  { 2, A_CAMINA, -150, 0, -700, 0, 1400 }, { 6, A_SENTADO, 330, 0, -200, -1.5708f, 0 }, { 0, A_JUEGA, -420, 0, 250, 1.2f, 0 }, { 5, A_FRIO, 160, 0, 240, 3.6f, 0 },
  { 3, A_SENTADO2, 330, 0, -110, -1.5708f, 0 }, { 8, A_CAMINA, 120, 0, 900, 3.14159f, 1500 }, { 1, A_AGACHADO, -520, 0, 420, 2.2f, 0 }, { 7, A_PARADO, 215, 0, 330, 2.4f, 0 },
  { 4, A_CAMINA, -900, 0, -300, 1.5708f, 1700 }, { 9, A_MIRA, -330, 0, -420, .6f, 0 }, { 0, A_CORRE, 500, 0, -900, 0, 1600 }, { 5, A_SENTADO, 330, 0, 480, -1.5708f, 0 },
  { 6, A_CAMINA, -60, 0, 600, 3.14159f, 1300 }, { 2, A_FRIO, -700, 0, 700, 2.0f, 0 }, { 1, A_JUEGA, -620, 0, 60, .3f, 0 }, { 8, A_PARADO, -260, 0, -480, 3.9f, 0 },
  { 3, A_CAMINA, 700, 0, 900, -1.5708f, 1500 }, { 9, A_SENTADO2, 330, 0, 570, -1.5708f, 0 }, { 7, A_MIRA, 520, 0, 120, -2.2f, 0 }, { 4, A_FRIO, 580, 0, 190, 2.6f, 0 },
  { 5, A_CAMINA, -1200, 0, 500, 0, 900 }, { 2, A_PARADO, 900, 0, -500, 1.0f, 0 }, { 0, A_AGACHADO, 800, 0, -420, -1.0f, 0 }, { 6, A_FRIO, -1000, 0, -800, .4f, 0 } };
#endif
static double resto(double a, double b) { return a - floor(a / b) * b; } /* sin fmod: pediria glibc 2.38 */
/* huesos de la persona k en el instante t: muestra interpolada de la animacion, girada y puesta en su sitio; en la cuarta fila va la luz */
static void postura(int k, double t, M4 *H) { const Persona *p = &GE[k]; const Anim *a = &AN[MO[p->m].esq][p->a]; const unsigned nh = NHE[MO[p->m].esq]; float x = p->x, z = p->z, g = p->g;
  double u = resto(t + k * 1.37, a->modo ? 2 * a->ciclo : a->ciclo) / a->ciclo; float s; unsigned i0, i1;
  if (a->modo) { if (u > 1) u = 2 - u; s = (float)u * (a->nm - 1); i0 = (unsigned)s; if (i0 > a->nm - 2) i0 = a->nm - 2; i1 = i0 + 1; } else { s = (float)u * a->nm; i0 = (unsigned)s % a->nm; i1 = (i0 + 1) % a->nm; }
  float f = s - (float)(unsigned)s; if (a->modo && s >= a->nm - 1) f = 1;
  if (a->avance > 0 && p->largo > 0) { /* paseo: recta, media vuelta de radio r, recta de regreso, media vuelta. Velocidad = avance del ciclo original */
    const float r = 60, pi = 3.14159265f; float per = 2 * p->largo + 2 * pi * r, d = (float)resto((t + k * 1.37) * a->avance / a->ciclo, per), lx, lz, lg;
    if (d < p->largo) { lx = 0; lz = d; lg = 0; } else if (d < p->largo + pi * r) { float o = (d - p->largo) / r; lx = r - r * cosf(o); lz = p->largo + r * sinf(o); lg = o; }
    else if (d < 2 * p->largo + pi * r) { lx = 2 * r; lz = p->largo - (d - p->largo - pi * r); lg = pi; } else { float o = (d - 2 * p->largo - pi * r) / r; lx = r + r * cosf(o); lz = -r * sinf(o); lg = pi + o; }
    float c = cosf(g), n = sinf(g); x += c * lx + n * lz; z += -n * lx + c * lz; g += lg; }
  float py = p->largo > 0 ? GENTE_SUELO(x, z, p->y) : p->y; /* el que camina sigue el suelo; los quietos llevan su altura en la tabla */
  float c = cosf(g), n = sinf(g); const float *A = a->m + i0 * nh * 12, *B = a->m + i1 * nh * 12; static const float Lz[3] = { -.35f, .80f, .48f };
  for (unsigned i = 0; i < nh; i++, A += 12, B += 12) { float q[12]; float32x4_t fv = vdupq_n_f32(f); for (int e = 0; e < 12; e += 4) { float32x4_t va = vld1q_f32(A + e); vst1q_f32(q + e, vmlaq_f32(va, vsubq_f32(vld1q_f32(B + e), va), fv)); }
    float *m = H[i].m; for (int e = 0; e < 4; e++) { const float *v = q + e * 3; m[e * 4] = c * v[0] + n * v[2]; m[e * 4 + 1] = v[1]; m[e * 4 + 2] = -n * v[0] + c * v[2]; }
    m[12] += x; m[13] += py; m[14] += z; for (int e = 0; e < 3; e++) m[e * 4 + 3] = Lz[0] * m[e * 4] + Lz[1] * m[e * 4 + 1] + Lz[2] * m[e * 4 + 2]; m[15] = 1; } }
#ifndef LUZ0
#define LUZ0 150.f
#define LUZ1 100.f
#endif
static void piel(const Modelo *m, const M4 *H, Vs *s) { const Vr *v = m->v;
  for (unsigned i = 0; i < m->nv; i++, v++, s++) { const float *a = H[v->b[0]].m; float32x4_t c0 = vld1q_f32(a), c1 = vld1q_f32(a + 4), c2 = vld1q_f32(a + 8), c3 = vld1q_f32(a + 12);
    __builtin_prefetch(v + 4);
    if (v->w > 0) { const float *b = H[v->b[1]].m; float w = v->w; c0 = vmlaq_n_f32(c0, vsubq_f32(vld1q_f32(b), c0), w); c1 = vmlaq_n_f32(c1, vsubq_f32(vld1q_f32(b + 4), c1), w); c2 = vmlaq_n_f32(c2, vsubq_f32(vld1q_f32(b + 8), c2), w); c3 = vmlaq_n_f32(c3, vsubq_f32(vld1q_f32(b + 12), c3), w); }
    float32x4_t p = vmlaq_n_f32(vmlaq_n_f32(vmlaq_n_f32(c3, c0, v->p[0]), c1, v->p[1]), c2, v->p[2]);
    float l = vgetq_lane_f32(c0, 3) * v->n[0] + vgetq_lane_f32(c1, 3) * v->n[1] + vgetq_lane_f32(c2, 3) * v->n[2]; l = l > 0 ? LUZ0 + LUZ1 * l : LUZ0 + 45.f * l; unsigned q = l > 255 ? 255 : (unsigned)l;
    vst1_f32(s->p, vget_low_f32(p)); vst1q_lane_f32(s->p + 2, p, 2); s->uv[0] = v->uv[0]; s->uv[1] = v->uv[1]; *(unsigned *)s->c = q * 0x10101u | 0xff000000u; } }
/* comprobacion al arrancar: la misma cuenta sin NEON; devuelve la mayor diferencia de posicion */
static float prueba_piel(void) { M4 H[NH]; float peor = 0; for (int k = 0; k < MAXP; k++) { const Modelo *m = &MO[GE[k].m]; postura(k, 3.3, H); piel(m, H, listo);
    for (unsigned i = 0; i < m->nv; i++) { const Vr *v = m->v + i; for (int e = 0; e < 3; e++) { float r[2]; for (int b = 0; b < 2; b++) { const float *a = H[v->b[b]].m; r[b] = a[e] * v->p[0] + a[4 + e] * v->p[1] + a[8 + e] * v->p[2] + a[12 + e]; }
        float x = fabsf(r[0] * (1 - v->w) + r[1] * v->w - listo[i].p[e]); if (!(x <= peor)) peor = x; } } } return peor; }
static int carga_gente(const char *arch, long *bytes) { FILE *f = fopen(arch, "rb"); unsigned cab[5], mx = 0; if (!f || fread(cab, 4, 5, f) != 5 || memcmp(cab, "GEN3", 4) || cab[1] > MAXM || cab[2] > MAXT || cab[3] > MAXE || cab[4] != NANIM) return 0;
  nmod = cab[1]; unsigned nt = cab[2], ne = cab[3]; if (fread(NHE, 4, ne, f) != ne) return 0; for (unsigned e = 0; e < ne; e++) if (NHE[e] < 1 || NHE[e] > NH) return 0;
  for (unsigned i = 0; i < nmod; i++) { Modelo *m = &MO[i]; if (fread(m, 4, 5, f) != 5 || m->nv > 65535 || m->ni > 200000 || m->ng > 8 || m->esq >= ne) return 0;
    unsigned ti = (m->ni * 2 + 3) & ~3u; unsigned short *ix = malloc(ti); m->v = malloc(m->nv * 40); m->g = malloc(m->ng * 12); if (fread(m->v, 40, m->nv, f) != m->nv || fread(ix, 1, ti, f) != ti || fread(m->g, 12, m->ng, f) != m->ng) return 0;
    for (unsigned q = 0; q < m->nv; q++) if (m->v[q].b[0] >= NHE[m->esq] || m->v[q].b[1] >= NHE[m->esq]) return 0;
    for (unsigned q = 0; q < m->ng; q++) if (m->g[q][0] >= nt || m->g[q][1] + m->g[q][2] > m->ni) return 0;
    glGenBuffers(1, &m->bi); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m->bi); glBufferData(GL_ELEMENT_ARRAY_BUFFER, m->ni * 2, ix, GL_STATIC_DRAW); free(ix); if (m->nv > mx) mx = m->nv; }
  for (unsigned e = 0; e < ne; e++) for (int a = 0; a < NANIM; a++) { Anim *n = &AN[e][a]; unsigned z = NHE[e] * 48; if (fread(n, 4, 4, f) != 4 || n->nm < 2 || n->nm > 4000) return 0; n->m = malloc(n->nm * z); if (fread(n->m, z, n->nm, f) != n->nm) return 0; *bytes += n->nm * z; }
  glGenTextures(nt, TG); for (unsigned i = 0; i < nt; i++) { unsigned d[3]; if (fread(d, 4, 3, f) != 3 || d[0] > 1024 || d[1] > 1024) return 0; void *q = malloc(d[0] * d[1] * 2); if (fread(q, d[0] * 2, d[1], f) != d[1]) return 0;
    glBindTexture(GL_TEXTURE_2D, TG[i]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, d[0], d[1], 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, q); glGenerateMipmap(GL_TEXTURE_2D); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); *bytes += d[0] * d[1] * 8 / 3; free(q); }
  fclose(f); listo = malloc(mx * sizeof(Vs)); glGenBuffers(MAXP, BG); return 1; }
static void apunta(GLuint bv) { glBindBuffer(GL_ARRAY_BUFFER, bv); glVertexAttribPointer(0, 3, GL_FLOAT, 0, 24, 0); glVertexAttribPointer(1, 2, GL_FLOAT, 0, 24, (void *)12); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, 1, 24, (void *)20); }
/* calcula y dibuja n personas. cam = posicion de la camara, fr = hacia donde mira (unitario). Suma en tp[0] la cuenta (huesos + piel) y en tp[1] subir y pedir el dibujo.
   Ahorro: quien queda detras de la camara no se calcula ni se dibuja; a mas de LEJOS1 se recalcula 1 cuadro de cada 2 y a mas de LEJOS2 1 de cada 4 (se dibuja siempre, con su ultimo bufer). */
#ifndef LEJOS1
#define LEJOS1 1200.f
#define LEJOS2 2400.f
#endif
static void gente(int n, double t, const float *cam, const float *fr, double *tp) { M4 H[NH]; cuadro_g++; g_calc = g_dib = g_tri = 0;
  for (int k = 0; k < n && k < MAXP; k++) { const Modelo *m = &MO[GE[k].m]; double a = ms(); postura(k, t, H); /* los huesos se calculan siempre: son baratos y dan la posicion real del que camina */
    float dx = H[0].m[12] - cam[0], dy = H[0].m[13] + 90 - cam[1], dz = H[0].m[14] - cam[2], del = dx * fr[0] + dy * fr[1] + dz * fr[2], d2 = dx * dx + dy * dy + dz * dz;
    if (del < -150 || d2 > g_ver * g_ver) { tp[0] += ms() - a; continue; }
    unsigned cada = d2 > LEJOS2 * LEJOS2 ? 4 : d2 > LEJOS1 * LEJOS1 ? 2 : 1; int toca = !hecho[k] || (cuadro_g + k) % cada == 0; double b = a;
    apunta(BG[k]); if (toca) { piel(m, H, listo); b = ms(); glBufferData(GL_ARRAY_BUFFER, m->nv * 24, listo, GL_STREAM_DRAW); hecho[k] = 1; g_calc++; tp[0] += b - a; } /* se redefine entero: lima da un bufer nuevo y no espera al cuadro anterior */
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m->bi); for (unsigned g = 0; g < m->ng; g++) { glBindTexture(GL_TEXTURE_2D, TG[m->g[g][0]]); glDrawElements(GL_TRIANGLES, m->g[g][2], GL_UNSIGNED_SHORT, (void *)(size_t)(m->g[g][1] * 2)); }
    g_dib += m->ng; g_tri += m->ni / 3; tp[1] += ms() - b; } }
