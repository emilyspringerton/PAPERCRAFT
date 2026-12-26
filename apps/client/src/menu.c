/* menu.c -- the first screen: play here, walk into a game on this network, or log in. A list you can point at, tap, walk with the
 * arrows or a pad. */
#ifdef _WIN32
#include <winsock2.h>
#endif
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "client.h"
#include "platform.h"
#include "../../../packages/common/papercraft_world.h"
#include "../../../packages/arcade/arc_sim.h"
#include "../../../packages/common/hud_text.h"

#define ROWS_MAX 16
typedef struct { char text[64], sub[64]; int act, arg; } Row;
enum { ACT_HOST = 1, ACT_JOIN, ACT_ADDRESS, ACT_ONLINE, ACT_QUIT };
#define ROW_W 640.0f
#define ROW_H 56.0f
#define ROW_STEP 64.0f
#define ROW_TOP (PC_VIEW_H - 190.0f)

static void centered(const char *t, float cx, float y, float s) { pc_draw_string(t, cx - 0.6f * s * (float)strlen(t), y, s); }

static const char *level_name(int level) { return level == PC_LEVEL_ARCADE ? "ARCADE" : level == PC_LEVEL_CONSTRUCT ? "CONSTRUCT" : "CITY"; }

static int build(Row r[ROWS_MAX], const PcLanGame *g, int n) {
    int k = 0;
    memset(r, 0, sizeof(Row) * ROWS_MAX);
    snprintf(r[k].text, sizeof r[k].text, "ARCADE"); snprintf(r[k].sub, sizeof r[k].sub, "CAPTURE THE FLAG, OPEN TO THIS NETWORK"); r[k].act = ACT_HOST; r[k++].arg = PC_LEVEL_ARCADE;
    for (int i = 0; i < n && k < 5; i++) {
        snprintf(r[k].text, sizeof r[k].text, "JOIN %s", g[i].info.name);
        if (g[i].info.level_id == PC_LEVEL_ARCADE) snprintf(r[k].sub, sizeof r[k].sub, "ARCADE ON %s  %d:%d  %d PLAYING", arc_map_name(g[i].info.map), g[i].info.score[0], g[i].info.score[1], g[i].info.players);
        else snprintf(r[k].sub, sizeof r[k].sub, "%s  %d/%d  %s", level_name(g[i].info.level_id), g[i].info.players, g[i].info.players_max, g[i].ip);
        r[k].act = ACT_JOIN; r[k++].arg = i;
    }
    snprintf(r[k].text, sizeof r[k].text, "CONSTRUCT"); snprintf(r[k].sub, sizeof r[k].sub, "THE SANDBOX: BUILD, BREAK, LOOK AROUND"); r[k].act = ACT_HOST; r[k++].arg = PC_LEVEL_CONSTRUCT;
    snprintf(r[k].text, sizeof r[k].text, "JOIN BY ADDRESS"); r[k++].act = ACT_ADDRESS;
    snprintf(r[k].text, sizeof r[k].text, "ONLINE"); snprintf(r[k].sub, sizeof r[k].sub, "LOG IN TO THE CITY"); r[k++].act = ACT_ONLINE;
    snprintf(r[k].text, sizeof r[k].text, "QUIT"); r[k++].act = ACT_QUIT;
    return k;
}

static void draw(SDL_Window *win, int vw, int vh, const Row *r, int n, int cur, const PcCfg *cfg, const char *notice, const char *typing) {
    float cx = (float)vw / 2.0f; char line[96], me[16];
    glDisable(GL_DEPTH_TEST);
    glClearColor(0.10f, 0.13f, 0.17f, 1.0f); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, vw, 0, vh, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glColor3f(0.95f, 0.93f, 0.86f); glLineWidth(2.0f); centered("PAPERCRAFT", cx, (float)vh - 100.0f, 36.0f); glLineWidth(1.0f);
    pc_lan_my_address(me);
    snprintf(line, sizeof line, "%s%s%s", cfg->name, me[0] ? " AT " : "", me);
    glColor3f(0.55f, 0.63f, 0.70f); centered(line, cx, (float)vh - 140.0f, 9.0f);
    if (typing) {
        glColor3f(0.75f, 0.8f, 0.85f); centered("THE ADDRESS ON THE OTHER PLAYER'S SCREEN", cx, (float)vh - 250.0f, 10.0f);
        glColor3f(0.17f, 0.23f, 0.29f); glRectf(cx - 220.0f, (float)vh - 340.0f, cx + 220.0f, (float)vh - 284.0f);
        snprintf(line, sizeof line, "%s_", typing); glColor3f(1.0f, 1.0f, 1.0f); centered(line, cx, (float)vh - 320.0f, 16.0f);
        glColor3f(0.55f, 0.63f, 0.70f); centered("ENTER TO JOIN -- ESC TO GO BACK", cx, (float)vh - 385.0f, 9.0f);
    } else for (int i = 0; i < n; i++) {
        float top = ROW_TOP - ROW_STEP * (float)i;
        if (i == cur) glColor3f(0.84f, 0.28f, 0.20f); else glColor3f(0.17f, 0.23f, 0.29f);
        glRectf(cx - ROW_W / 2.0f, top - ROW_H, cx + ROW_W / 2.0f, top);
        glColor3f(0.97f, 0.96f, 0.92f);
        centered(r[i].text, cx, top - (r[i].sub[0] ? 28.0f : 36.0f), 15.0f);
        if (r[i].sub[0]) { glColor3f(0.75f, 0.78f, 0.78f); centered(r[i].sub, cx, top - 47.0f, 8.0f); }
    }
    if (notice && notice[0]) { glColor3f(1.0f, 0.62f, 0.45f); centered(notice, cx, 24.0f, 10.0f); }
    SDL_GL_SwapWindow(win);
}

static int row_at(SDL_Window *win, int x, int y, int vw, int n) {
    float vx, vy; pc_view_from_window(win, x, y, &vx, &vy);
    for (int i = 0; i < n; i++) {
        float top = ROW_TOP - ROW_STEP * (float)i;
        if (fabsf(vx - (float)vw / 2.0f) < ROW_W / 2.0f && vy < top && vy > top - ROW_H) return i;
    }
    return -1;
}

int pc_menu(SDL_Window *win, PcCfg *cfg, const char *notice) {
    int vw = 1280, vh = PC_VIEW_H, cur = 0, n = 0, typing = 0, motions = 0;
    char addr[32] = "", note[96];
    snprintf(note, sizeof note, "%s", notice ? notice : "");
    Row rows[ROWS_MAX]; PcLanGame games[PC_LAN_GAMES_MAX];
    SDL_SetRelativeMouseMode(SDL_FALSE);
    pc_lan_scan_open();
    for (;;) {
        pc_lan_scan_step();
        int act_before = n ? rows[cur].act : 0, arg_before = n ? rows[cur].arg : 0;
        n = build(rows, games, pc_lan_scan_games(games));
        for (int i = 0; i < n; i++) if (rows[i].act == act_before && rows[i].arg == arg_before) cur = i;   /* the list grew: stay on what we were on */
        if (cur >= n) cur = n - 1;
        int go = -1; SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) { pc_lan_scan_close(); return PC_MENU_QUIT; }
            int key = e.type == SDL_KEYDOWN ? (int)e.key.keysym.sym : 0;
            if (typing) {
                if (e.type == SDL_TEXTINPUT) {
                    for (const char *c = e.text.text; *c; c++) { size_t l = strlen(addr); if (strchr("0123456789.:", *c) && l + 1 < 22) { addr[l] = *c; addr[l + 1] = 0; } }
                } else if (key == SDLK_BACKSPACE && addr[0]) addr[strlen(addr) - 1] = 0;
                else if (key == SDLK_ESCAPE || key == SDLK_AC_BACK) { typing = 0; SDL_StopTextInput(); }
                else if ((key == SDLK_RETURN || key == SDLK_KP_ENTER) && addr[0]) {
                    char *colon = strchr(addr, ':'); cfg->server_port = colon ? atoi(colon + 1) : 7799; if (colon) *colon = 0;
                    snprintf(cfg->server_host, sizeof cfg->server_host, "%s", addr);
                    SDL_StopTextInput();
                    if (pc_lan_ask(cfg)) { pc_lan_scan_close(); return PC_MENU_JOIN; }
                    typing = 0; snprintf(note, sizeof note, "NO GAME ANSWERS AT %s", cfg->server_host);
                }
                continue;
            }
            if (key == SDLK_ESCAPE || key == SDLK_AC_BACK) { pc_lan_scan_close(); return PC_MENU_QUIT; }
            if (key == SDLK_UP || key == SDLK_w) cur = (cur + n - 1) % n;
            if (key == SDLK_DOWN || key == SDLK_s) cur = (cur + 1) % n;
            if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) go = cur;
            if (e.type == SDL_CONTROLLERBUTTONDOWN) {
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_UP) cur = (cur + n - 1) % n;
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_DOWN) cur = (cur + 1) % n;
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_A) go = cur;
            }
            if (e.type == SDL_MOUSEMOTION && (e.motion.xrel || e.motion.yrel) && motions++ > 0) {   /* the first one is only where the pointer already was */
                int r = row_at(win, e.motion.x, e.motion.y, vw, n); if (r >= 0) cur = r;
            }
            if (e.type == SDL_MOUSEBUTTONUP) { int r = row_at(win, e.button.x, e.button.y, vw, n); if (r >= 0) go = cur = r; }
        }
        if (go >= 0) switch (rows[go].act) {
            case ACT_HOST: cfg->start_level = rows[go].arg; pc_lan_scan_close(); return PC_MENU_HOST;
            case ACT_JOIN: {
                const PcLanGame *g = &games[rows[go].arg];
                snprintf(cfg->server_host, sizeof cfg->server_host, "%s", g->ip); cfg->server_port = g->port; cfg->start_level = g->info.level_id;
                pc_lan_scan_close(); return PC_MENU_JOIN;
            }
            case ACT_ADDRESS: typing = 1; note[0] = 0; SDL_StartTextInput(); break;
            case ACT_ONLINE: pc_lan_scan_close(); return PC_MENU_ONLINE;
            default: pc_lan_scan_close(); return PC_MENU_QUIT;
        }
        pc_view_update(win, &vw, &vh);
        draw(win, vw, vh, rows, n, cur, cfg, note, typing ? addr : NULL);
        SDL_Delay(16);
    }
}
