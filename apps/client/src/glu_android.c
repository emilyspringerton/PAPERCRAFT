/* glu_android.c -- the two GLU calls the client makes; the NDK has no GLU and gl4es only declares it. The same maths as Mesa's libGLU
 * (from SHANKPIT/apps/lobby/src/android_glu.c). */
#include <GL/gl.h>
#include <math.h>

void gluPerspective(GLdouble fovy, GLdouble aspect, GLdouble zn, GLdouble zf) {
    GLdouble ymax = zn * tan(fovy * 3.14159265358979323846 / 360.0), xmax = ymax * aspect;
    glFrustum(-xmax, xmax, -ymax, ymax, zn, zf);
}

void gluLookAt(GLdouble ex, GLdouble ey, GLdouble ez, GLdouble cx, GLdouble cy, GLdouble cz,
               GLdouble ux, GLdouble uy, GLdouble uz) {
    GLdouble f[3] = { cx - ex, cy - ey, cz - ez }, u[3] = { ux, uy, uz }, s[3];
    GLdouble fl = sqrt(f[0]*f[0] + f[1]*f[1] + f[2]*f[2]);
    if (fl == 0.0) return;
    for (int i = 0; i < 3; i++) f[i] /= fl;
    s[0] = f[1]*u[2] - f[2]*u[1]; s[1] = f[2]*u[0] - f[0]*u[2]; s[2] = f[0]*u[1] - f[1]*u[0];
    GLdouble sl = sqrt(s[0]*s[0] + s[1]*s[1] + s[2]*s[2]);
    if (sl == 0.0) return;
    for (int i = 0; i < 3; i++) s[i] /= sl;
    u[0] = s[1]*f[2] - s[2]*f[1]; u[1] = s[2]*f[0] - s[0]*f[2]; u[2] = s[0]*f[1] - s[1]*f[0];
    GLdouble m[16] = { s[0], u[0], -f[0], 0,  s[1], u[1], -f[1], 0,  s[2], u[2], -f[2], 0,  0, 0, 0, 1 };
    glMultMatrixd(m);
    glTranslated(-ex, -ey, -ez);
}

