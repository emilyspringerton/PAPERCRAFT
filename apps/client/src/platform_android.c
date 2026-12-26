/* platform_android.c -- the native client on Android. Same recipe as SHANKPIT_OG (SHANKPIT/apps/lobby/src/android_platform.c):
 * SDL2's own activity hosts us, gl4es turns the client's fixed-function GL into GLES2. No Java of ours. */
#include <SDL2/SDL.h>
#include <GL/gl.h>
#include <android/log.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "platform.h"

extern void initialize_gl4es(void);      /* once, after the GLES context is current (NO_INIT_CONSTRUCTOR in the build) */

/* stdout and stderr go to logcat, tag PAPERCRAFT: `adb logcat -s PAPERCRAFT` */
static void *pump(void *arg) {
    int fd = (int)(long)arg; char buf[1024]; size_t n = 0; char c;
    while (read(fd, &c, 1) == 1) {
        if (c == '\n' || n == sizeof buf - 1) { buf[n] = 0; __android_log_write(ANDROID_LOG_INFO, "PAPERCRAFT", buf); n = 0; }
        else buf[n++] = c;
    }
    return NULL;
}

void pc_platform_start(void) {
    int p[2]; pthread_t t;
    if (pipe(p) == 0 && dup2(p[1], 1) >= 0 && dup2(p[1], 2) >= 0 && pthread_create(&t, NULL, pump, (void *)(long)p[0]) == 0) pthread_detach(t);
    const char *root = SDL_AndroidGetInternalStoragePath();   /* saves and settings are relative paths */
    if (!root || chdir(root) != 0) fprintf(stderr, "no internal storage: nothing will be saved\n");
}

void pc_platform_before_window(void) {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");      /* Back is Escape's job, not "kill the app" */
    setenv("LIBGL_ES", "2", 1);
}

void pc_platform_after_context(SDL_Window *win) {
    SDL_GLContext ctx = SDL_GL_GetCurrentContext();
    initialize_gl4es();
    /* gl4es's hardware probe leaves NO context current, while SDL still believes ours is: go through NULL to really bind it
     * again. Without this the screen is black (SHANKPIT e36fbe8). */
    SDL_GL_MakeCurrent(NULL, NULL);
    SDL_GL_MakeCurrent(win, ctx);
}
