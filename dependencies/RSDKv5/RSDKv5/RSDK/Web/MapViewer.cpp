// SPDX-License-Identifier: MIT
// sonicmania-mobile: level map support for the web viewer (web/map.html) and the Android in-game
// map overlay (MapOverlayView.java via androidHelpers.cpp). Everything is rendered on the user's
// device from their own Data.rsdk.
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE
#endif
#include <string>

using namespace RSDK;

static char webLayerNames[LAYER_COUNT][0x40];

// main loop hooks (RetroEngine.cpp): frames are counted so loads settle a fixed number of frames,
// and the viewer pauses the engine once a scene is loaded (saves battery on phones)
int32 webMapFrame  = 0;
bool32 webMapPaused = false;
volatile bool32 webMapPausedAck = false; // set by the main loop once it is parked
bool32 webMapCapturing = false; // set while web_map_sprite runs a Draw callback
static char webClassNames[OBJECT_COUNT][0x40];

void WebMap_SetLayerName(int32 layer, const char *name)
{
    if (layer >= 0 && layer < LAYER_COUNT)
        snprintf(webLayerNames[layer], sizeof(webLayerNames[layer]), "%s", name);
}

void WebMap_SetClassName(int32 classID, const char *name)
{
    if (classID >= 0 && classID < OBJECT_COUNT)
        snprintf(webClassNames[classID], sizeof(webClassNames[classID]), "%s", name);
}

static std::string webJson;

static void JsonStr(std::string &s, const char *v)
{
    s += '"';
    for (const char *c = v; *c; ++c) {
        if (*c == '"' || *c == '\\')
            s += '\\';
        if ((uint8)*c >= 0x20)
            s += *c;
    }
    s += '"';
}

extern "C" {

// engine booted and scene list available
EMSCRIPTEN_KEEPALIVE int web_map_ready() { return engine.initialized && sceneInfo.listData && sceneInfo.categoryCount > 0; }

// Android overlay: park / resume the main loop. Returns whether the loop is parked (safe to call map_*).
EMSCRIPTEN_KEEPALIVE int web_map_pause(int32 pause)
{
    if (pause && !webMapPaused) {
        webMapPausedAck = false;
        webMapPaused    = true;
#if RETRO_PLATFORM != RETRO_LINUX
        PauseSound();
#endif
    }
    else if (!pause && webMapPaused) {
        webMapPaused    = false;
        webMapPausedAck = false;
#if RETRO_PLATFORM != RETRO_LINUX
        ResumeSound();
#endif
    }
    return webMapPausedAck;
}

// player 1 position (world px) + facing; out[3] = 1 if a player entity exists
EMSCRIPTEN_KEEPALIVE void web_map_player(int32 *out)
{
    EntityBase *p = &objectEntityList[0];
    out[0] = p->position.x >> 16;
    out[1] = p->position.y >> 16;
    out[2] = p->direction;
    out[3] = p->classID != 0;
}

// is the current scene an actual level (map makes sense)? not menus, continue, special/bonus stages
EMSCRIPTEN_KEEPALIVE int32 web_map_available()
{
    if (sceneInfo.activeCategory >= sceneInfo.categoryCount || !sceneInfo.listCategory)
        return 0;
    if ((sceneInfo.state & 3) != ENGINESTATE_REGULAR && (sceneInfo.state & 3) != ENGINESTATE_PAUSED)
        return 0;
    const char *cat = sceneInfo.listCategory[sceneInfo.activeCategory].name;
    if (strcmp(cat, "Mania Mode") && strcmp(cat, "Encore Mode"))
        return 0;
    return objectEntityList[0].classID != 0;
}

// change the level zoom (lines shown) right away, no restart
// debugging: the engine's screen 0 frame buffer (RGB565) and its pitch
EMSCRIPTEN_KEEPALIVE uint16 *web_dbg_frame(int32 *pitchOut)
{
    *pitchOut = screens[0].pitch;
    return screens[0].frameBuffer;
}
EMSCRIPTEN_KEEPALIVE void web_set_zoom(int32 lines) { SM_SetZoom(lines); }
EMSCRIPTEN_KEEPALIVE void web_set_loose_camera(int32 on) { SM_SetLooseCamera(on); }
EMSCRIPTEN_KEEPALIVE void web_set_jump_volume(int32 percent) { SM_SetJumpVolume(percent); }
EMSCRIPTEN_KEEPALIVE int32 web_get_emeralds(void) { return smEmeralds; }
EMSCRIPTEN_KEEPALIVE void web_set_no_flight_assist(int32 on) { SM_SetNoFlightAssist(on); }
EMSCRIPTEN_KEEPALIVE void web_set_flight_cancel(int32 on) { SM_SetFlightCancel(on); }
EMSCRIPTEN_KEEPALIVE void web_set_music_volume(int32 percent) { SM_SetMusicVolume(percent); }
EMSCRIPTEN_KEEPALIVE void web_set_sfx_volume(int32 percent) { SM_SetSfxVolume(percent); }

// touch debugging: what the engine currently sees (count, x0, y0, screen w/h, frame, screen x/y)
EMSCRIPTEN_KEEPALIVE void web_touch_state(float *out)
{
    out[0] = (float)touchInfo.count;
    out[1] = touchInfo.x[0];
    out[2] = touchInfo.y[0];
    out[3] = (float)screens[0].size.x;
    out[4] = (float)screens[0].size.y;
    out[5] = (float)webMapFrame;
    out[6] = (float)screens[0].position.x;
    out[7] = (float)screens[0].position.y;
}

// switch 4:3 / 16:9 right away: baseW = screen width at 240 lines, window = new canvas size
EMSCRIPTEN_KEEPALIVE void web_set_aspect(int32 baseW, int32 winW, int32 winH)
{
    SM_SetAspect(baseW);
    SM_SetGameWindow(winW, winH);
}

// portrait touch menus: screen size for the menu scene and the canvas size that fills the display (w = 0: off)
EMSCRIPTEN_KEEPALIVE void web_set_menu_screen(int32 w, int32 h, int32 winW, int32 winH) { SM_SetMenuScreen(w, h, winW, winH); }
// 0 game, 1 menu, 2 intro (logos / title), 3 intro while a video plays (the page restarts the backdrop fade)
EMSCRIPTEN_KEEPALIVE int32 web_menu_active()
{
    if (smMenuActive == 2 && sceneInfo.state == ENGINESTATE_VIDEOPLAYBACK)
        return 3;
    return smMenuActive;
}

// silence music/sfx in the viewer
EMSCRIPTEN_KEEPALIVE void web_map_mute()
{
    engine.streamVolume  = 0;
    engine.soundFXVolume = 0;
}

EMSCRIPTEN_KEEPALIVE const char *web_map_scenes()
{
    webJson = "[";
    for (int32 c = 0; c < sceneInfo.categoryCount; ++c) {
        SceneListInfo *cat = &sceneInfo.listCategory[c];
        if (c)
            webJson += ',';
        webJson += "{\"name\":";
        JsonStr(webJson, cat->name);
        webJson += ",\"scenes\":[";
        for (int32 s = cat->sceneOffsetStart; s < cat->sceneOffsetEnd; ++s) {
            SceneListEntry *e = &sceneInfo.listData[s];
            if (s != cat->sceneOffsetStart)
                webJson += ',';
            webJson += "{\"name\":";
            JsonStr(webJson, e->name);
            webJson += ",\"folder\":";
            JsonStr(webJson, e->folder);
            webJson += ",\"id\":";
            JsonStr(webJson, e->id);
            webJson += ",\"pos\":" + std::to_string(s - cat->sceneOffsetStart);
#if RETRO_REV02
            webJson += ",\"filter\":" + std::to_string(e->filter);
#endif
            webJson += '}';
        }
        webJson += "]}";
    }
    webJson += ']';
    return webJson.c_str();
}

static int32 webLoading = 0;

EMSCRIPTEN_KEEPALIVE void web_map_load(int32 category, int32 pos)
{
    if (category < 0 || category >= sceneInfo.categoryCount)
        return;
    SceneListInfo *cat = &sceneInfo.listCategory[category];
    if (pos < 0 || cat->sceneOffsetStart + pos >= cat->sceneOffsetEnd)
        return;
    sceneInfo.activeCategory = category;
    sceneInfo.listPos        = cat->sceneOffsetStart + pos;
    for (int32 l = 0; l < LAYER_COUNT; ++l) webLayerNames[l][0] = 0;
    webLoading    = 1;
    webMapPaused  = false;
    LoadScene(); // sets ENGINESTATE_LOAD; the main loop does the work
}

// 0 = loading, 1 = loaded (scene is then frozen so objects stop moving)
EMSCRIPTEN_KEEPALIVE int web_map_status()
{
    if (!webLoading)
        return 1;
    static int32 loadedAt = -1;
    if ((sceneInfo.state & 0x3) == ENGINESTATE_LOAD) {
        loadedAt = -1;
        return 0;
    }
    if (loadedAt < 0)
        loadedAt = webMapFrame;
    if (webMapFrame - loadedAt < 4) // let a few frames run so StageLoad palettes/objects settle
        return 0;
    sceneInfo.state = ENGINESTATE_FROZEN;
    webLoading      = 0;
    loadedAt        = -1;
    webMapPaused    = true;
    return 1;
}

static int32 webInfoAll = 0;
EMSCRIPTEN_KEEPALIVE void web_map_info_all(int32 on) { webInfoAll = on; } // include the reserved slots (debugging)
EMSCRIPTEN_KEEPALIVE const char *web_map_info()
{
    webJson = "{\"layers\":[";
    bool first = true;
    for (int32 l = 0; l < LAYER_COUNT; ++l) {
        TileLayer *layer = &tileLayers[l];
        if (!layer->layout || !layer->xsize || !layer->ysize)
            continue;
        if (!first)
            webJson += ',';
        first = false;
        webJson += "{\"index\":" + std::to_string(l) + ",\"name\":";
        JsonStr(webJson, webLayerNames[l]);
        webJson += ",\"type\":" + std::to_string(layer->type) + ",\"drawGroup\":" + std::to_string(layer->drawGroup[0])
                   + ",\"w\":" + std::to_string(layer->xsize) + ",\"h\":" + std::to_string(layer->ysize) + '}';
    }
    webJson += "],\"objects\":[";
    first = true;
    for (int32 e = webInfoAll ? 0 : RESERVE_ENTITY_COUNT; e < RESERVE_ENTITY_COUNT + SCENEENTITY_COUNT; ++e) {
        EntityBase *ent = &objectEntityList[e];
        if (!ent->classID)
            continue;
        int32 global = stageObjectIDs[ent->classID];
        const char *name = (global >= 0 && global < OBJECT_COUNT) ? webClassNames[global] : "";
        if (!first)
            webJson += ',';
        first = false;
        webJson += "[";
        JsonStr(webJson, name);
        webJson += "," + std::to_string(ent->position.x >> 16) + "," + std::to_string(ent->position.y >> 16) + "," + std::to_string(e) + ","
                   + std::to_string(ent->drawGroup) + "," + std::to_string(ent->visible ? 1 : 0) + "]";
    }
    webJson += "]}";
    return webJson.c_str();
}

// Render a w x h pixel region of a tile layer (pixel coords) into out (RGBA8888).
// Transparent pixels are written as 0.
EMSCRIPTEN_KEEPALIVE void web_map_render(int32 layerID, int32 px, int32 py, int32 w, int32 h, uint32 *out)
{
    memset(out, 0, sizeof(uint32) * w * h);
    if (layerID < 0 || layerID >= LAYER_COUNT)
        return;
    TileLayer *layer = &tileLayers[layerID];
    if (!layer->layout)
        return;

    uint32 pal[PALETTE_BANK_SIZE];
    for (int32 i = 0; i < PALETTE_BANK_SIZE; ++i) {
        uint16 c = fullPalette[0][i];
        uint32 r = ((c >> 11) & 0x1F) << 3, g = ((c >> 5) & 0x3F) << 2, b = (c & 0x1F) << 3;
        pal[i] = 0xFF000000u | (b << 16) | (g << 8) | r; // little-endian RGBA bytes
    }

    for (int32 y = 0; y < h; ++y) {
        int32 wy = py + y;
        if (wy < 0 || wy >= layer->ysize * TILE_SIZE)
            continue;
        int32 ty = wy >> 4, iy = wy & 0xF;
        for (int32 x = 0; x < w; ++x) {
            int32 wx = px + x;
            if (wx < 0 || wx >= layer->xsize * TILE_SIZE)
                continue;
            uint16 tile = layer->layout[(wx >> 4) + (ty << layer->widthShift)];
            if (tile == 0xFFFF)
                continue;
            int32 flip = (tile >> 10) & 3;
            uint8 idx  = tilesetPixels[TILE_DATASIZE * (tile & 0x3FF) + (TILE_COUNT * TILE_DATASIZE) * flip + (iy << 4) + (wx & 0xF)];
            if (idx)
                out[x + y * w] = pal[idx];
        }
    }
}

// ---- sprites / mip tiles (from the map viewer review prototype) ----
#define WEBSPR_W (512)
#define WEBSPR_H (240)
static uint16 webSprFB[2][WEBSPR_W * WEBSPR_H];

// Draw ONE entity through its own Draw callback, alone, centred in an offscreen 512x240 "screen".
// Rendered twice (black / white backdrop) so alpha can be recovered. Cropped RGBA goes to out.
// meta: [0]=offset x of crop relative to entity pos, [1]=offset y, [2]=w, [3]=h, [4]=hash, [5]=touches-edge flag, [6]=useEditorDraw used
// returns 1 if anything was drawn
EMSCRIPTEN_KEEPALIVE int web_map_sprite(int32 slot, uint32 *out, int32 *meta, int32 mode)
{
    for (int32 i = 0; i < 7; ++i) meta[i] = 0;
    if (slot < 0 || slot >= ENTITY_COUNT)
        return 0;
    EntityBase *ent = &objectEntityList[slot];
    if (!ent->classID)
        return 0;
    ObjectClass *cls = &objectClassList[stageObjectIDs[ent->classID]];
    // mode 0: draw as-is; 1: editorDraw
    auto drawFn = mode == 1 ? cls->editorDraw : cls->draw; // std::function with the mod loader on
    if (!drawFn)
        return 0;
    if (mode == 0 && !ent->visible)
        return 0;

    ScreenInfo *scr = &screens[0];
    Vector2 sPos = scr->position, sSize = scr->size, sCenter = scr->center;
    int32 sPitch = scr->pitch, c1 = scr->clipBound_X1, c2 = scr->clipBound_Y1, c3 = scr->clipBound_X2, c4 = scr->clipBound_Y2, sWater = scr->waterDrawPos;
    uint8 sLine[SCREEN_YSIZE];
    memcpy(sLine, gfxLineBuffer, sizeof(sLine));
    Entity *sEnt       = sceneInfo.entity;
    int32 sSlot        = sceneInfo.entitySlot, sGroup = sceneInfo.currentDrawGroup, sScreenID = sceneInfo.currentScreenID;
    ScreenInfo *sScr   = currentScreen;
    bool32 sValid      = validDraw;
    EntityBase backup  = *ent; // draw callbacks occasionally touch entity state

    scr->position.x = (ent->position.x >> 16) - WEBSPR_W / 2;
    scr->position.y = (ent->position.y >> 16) - WEBSPR_H / 2;
    scr->size.x = WEBSPR_W; scr->size.y = WEBSPR_H; scr->pitch = WEBSPR_W;
    scr->center.x = WEBSPR_W / 2; scr->center.y = WEBSPR_H / 2;
    memset(gfxLineBuffer, 0, sizeof(sLine));

    bool32 drew = false;
    for (int32 pass = 0; pass < 2; ++pass) {
        memset(scr->frameBuffer, pass ? 0xFF : 0x00, sizeof(uint16) * WEBSPR_W * WEBSPR_H);
        scr->clipBound_X1 = 0; scr->clipBound_Y1 = 0; scr->clipBound_X2 = WEBSPR_W; scr->clipBound_Y2 = WEBSPR_H;
        scr->waterDrawPos = WEBSPR_H;
        *ent                       = backup;
        currentScreen              = scr;
        sceneInfo.currentScreenID  = 0;
        sceneInfo.currentDrawGroup = ent->drawGroup;
        sceneInfo.entity           = (Entity *)ent;
        sceneInfo.entitySlot       = slot;
        validDraw                  = false;
        webMapCapturing            = true;
        drawFn();
        webMapCapturing            = false;
        drew |= validDraw;
        memcpy(webSprFB[pass], scr->frameBuffer, sizeof(uint16) * WEBSPR_W * WEBSPR_H);
    }

    *ent = backup;
    scr->position = sPos; scr->size = sSize; scr->center = sCenter; scr->pitch = sPitch;
    scr->clipBound_X1 = c1; scr->clipBound_Y1 = c2; scr->clipBound_X2 = c3; scr->clipBound_Y2 = c4; scr->waterDrawPos = sWater;
    memcpy(gfxLineBuffer, sLine, sizeof(sLine));
    sceneInfo.entity = sEnt; sceneInfo.entitySlot = sSlot; sceneInfo.currentDrawGroup = sGroup; sceneInfo.currentScreenID = sScreenID;
    currentScreen = sScr; validDraw = sValid;

    // bbox of pixels that are not fully transparent (black pass == 0x0000 and white pass == 0xFFFF)
    int32 x0 = WEBSPR_W, y0 = WEBSPR_H, x1 = -1, y1 = -1;
    for (int32 y = 0; y < WEBSPR_H; ++y)
        for (int32 x = 0; x < WEBSPR_W; ++x) {
            int32 i = x + y * WEBSPR_W;
            if (webSprFB[0][i] == 0x0000 && webSprFB[1][i] == 0xFFFF)
                continue;
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
        }
    if (x1 < 0)
        return 0;
    int32 w = x1 - x0 + 1, h = y1 - y0 + 1;
    uint32 hash = 2166136261u;
    for (int32 y = 0; y < h; ++y)
        for (int32 x = 0; x < w; ++x) {
            int32 i  = (x0 + x) + (y0 + y) * WEBSPR_W;
            uint16 b = webSprFB[0][i], wv = webSprFB[1][i];
            uint32 px;
            if (b == wv) {
                uint32 r = ((b >> 11) & 0x1F) << 3, g = ((b >> 5) & 0x3F) << 2, bl = (b & 0x1F) << 3;
                px = 0xFF000000u | (bl << 16) | (g << 8) | r;
            }
            else {
                int32 gb = (b >> 5) & 0x3F, gw = (wv >> 5) & 0x3F;
                int32 a = 255 - ((gw - gb) * 255) / 63;
                if (a <= 0)
                    px = 0;
                else {
                    if (a > 255) a = 255;
                    int32 r = ((((b >> 11) & 0x1F) << 3) * 255) / a, g = ((gb << 2) * 255) / a, bl = (((b & 0x1F) << 3) * 255) / a;
                    if (r > 255) r = 255;
                    if (g > 255) g = 255;
                    if (bl > 255) bl = 255;
                    px = ((uint32)a << 24) | (bl << 16) | (g << 8) | r;
                }
            }
            out[x + y * w] = px;
            hash = (hash ^ px) * 16777619u;
        }
    hash = (hash ^ (uint32)w) * 16777619u;
    hash = (hash ^ (uint32)h) * 16777619u;
    meta[0] = x0 - WEBSPR_W / 2; meta[1] = y0 - WEBSPR_H / 2; meta[2] = w; meta[3] = h; meta[4] = (int32)hash;
    meta[5] = (x0 == 0 || y0 == 0 || x1 == WEBSPR_W - 1 || y1 == WEBSPR_H - 1);
    meta[6] = drew;
    return 1;
}

// Box-filtered tile render: output is w x h pixels, each covering (1<<shift)^2 world pixels starting at px,py.
EMSCRIPTEN_KEEPALIVE void web_map_render_mip(int32 layerID, int32 px, int32 py, int32 w, int32 h, int32 shift, uint32 *out)
{
    memset(out, 0, sizeof(uint32) * w * h);
    if (layerID < 0 || layerID >= LAYER_COUNT || shift < 0 || shift > 5)
        return;
    TileLayer *layer = &tileLayers[layerID];
    if (!layer->layout)
        return;
    uint8 pr[PALETTE_BANK_SIZE], pg[PALETTE_BANK_SIZE], pb[PALETTE_BANK_SIZE];
    for (int32 i = 0; i < PALETTE_BANK_SIZE; ++i) {
        uint16 c = fullPalette[0][i];
        pr[i] = ((c >> 11) & 0x1F) << 3; pg[i] = ((c >> 5) & 0x3F) << 2; pb[i] = (c & 0x1F) << 3;
    }
    int32 n = 1 << shift, lw = layer->xsize * TILE_SIZE, lh = layer->ysize * TILE_SIZE;
    for (int32 y = 0; y < h; ++y)
        for (int32 x = 0; x < w; ++x) {
            uint32 r = 0, g = 0, b = 0, cnt = 0;
            for (int32 sy = 0; sy < n; ++sy) {
                int32 wy = py + (y << shift) + sy;
                if (wy < 0 || wy >= lh) continue;
                for (int32 sx = 0; sx < n; ++sx) {
                    int32 wx = px + (x << shift) + sx;
                    if (wx < 0 || wx >= lw) continue;
                    uint16 tile = layer->layout[(wx >> 4) + ((wy >> 4) << layer->widthShift)];
                    if (tile == 0xFFFF) continue;
                    uint8 idx = tilesetPixels[TILE_DATASIZE * (tile & 0xFFF) + ((wy & 0xF) << 4) + (wx & 0xF)];
                    if (!idx) continue;
                    r += pr[idx]; g += pg[idx]; b += pb[idx]; ++cnt;
                }
            }
            if (cnt) {
                uint32 a = (cnt * 255) >> (shift * 2);
                out[x + y * w] = (a << 24) | ((b / cnt) << 16) | ((g / cnt) << 8) | (r / cnt);
            }
        }
}


// Background backdrop for the current view: runs the engine's own parallax + layer drawing for every
// non-FG layer into screen 0 positioned at (camX, camY), w x h (h <= SCREEN_YSIZE), RGBA into out.
EMSCRIPTEN_KEEPALIVE void web_map_backdrop(int32 camX, int32 camY, int32 w, int32 h, uint32 *out)
{
    if (w > SCREEN_XMAX) w = SCREEN_XMAX;
    if (h > SCREEN_YSIZE) h = SCREEN_YSIZE;
    ScreenInfo *scr = &screens[0];
    Vector2 sPos = scr->position, sSize = scr->size, sCenter = scr->center;
    int32 sPitch = scr->pitch, c1 = scr->clipBound_X1, c2 = scr->clipBound_Y1, c3 = scr->clipBound_X2, c4 = scr->clipBound_Y2, sWater = scr->waterDrawPos;
    ScreenInfo *sScr = currentScreen;
    int32 sScreenID  = sceneInfo.currentScreenID;
    uint8 sLine[SCREEN_YSIZE];
    memcpy(sLine, gfxLineBuffer, sizeof(sLine));

    scr->position.x = camX; scr->position.y = camY;
    scr->size.x = w; scr->size.y = h; scr->pitch = w;
    scr->center.x = w / 2; scr->center.y = h / 2;
    scr->clipBound_X1 = 0; scr->clipBound_Y1 = 0; scr->clipBound_X2 = w; scr->clipBound_Y2 = h;
    scr->waterDrawPos = h;
    memset(gfxLineBuffer, 0, sizeof(sLine));
    memset(scr->frameBuffer, 0, sizeof(uint16) * w * h);
    currentScreen             = scr;
    sceneInfo.currentScreenID = 0;

    for (int32 group = 0; group < DRAWGROUP_COUNT; ++group) {
        for (int32 l = 0; l < LAYER_COUNT; ++l) {
            TileLayer *layer = &tileLayers[l];
            if (!layer->layout || layer->drawGroup[0] != group || group >= DRAWGROUP_COUNT)
                continue;
            if (!strncmp(webLayerNames[l], "FG", 2) || !strncmp(webLayerNames[l], "Foreground", 10))
                continue;
            ProcessParallax(layer);
            switch (layer->type) {
                case LAYER_HSCROLL: DrawLayerHScroll(layer); break;
                case LAYER_VSCROLL: DrawLayerVScroll(layer); break;
                case LAYER_BASIC: DrawLayerBasic(layer); break;
                default: break; // rotozoom layers are effects, skip
            }
        }
    }

    for (int32 i = 0; i < w * h; ++i) {
        uint16 c = scr->frameBuffer[i];
        uint32 r = ((c >> 11) & 0x1F) << 3, g = ((c >> 5) & 0x3F) << 2, b = (c & 0x1F) << 3;
        out[i] = 0xFF000000u | (b << 16) | (g << 8) | r;
    }

    scr->position = sPos; scr->size = sSize; scr->center = sCenter; scr->pitch = sPitch;
    scr->clipBound_X1 = c1; scr->clipBound_Y1 = c2; scr->clipBound_X2 = c3; scr->clipBound_Y2 = c4; scr->waterDrawPos = sWater;
    memcpy(gfxLineBuffer, sLine, sizeof(sLine));
    currentScreen = sScr; sceneInfo.currentScreenID = sScreenID;
}

// Android "level maps" (browsing every act from the menus): the scene that was running before (category, list
// position), and the way back to it: load it as the game would, resume the loop and the sound (the map loads leave
// the sound paused)
EMSCRIPTEN_KEEPALIVE void web_map_current(int32 *out)
{
    out[0] = sceneInfo.activeCategory;
    out[1] = sceneInfo.listPos - (sceneInfo.activeCategory < sceneInfo.categoryCount ? sceneInfo.listCategory[sceneInfo.activeCategory].sceneOffsetStart : 0);
}

EMSCRIPTEN_KEEPALIVE void web_map_return(int32 category, int32 pos)
{
    if (category < 0 || category >= sceneInfo.categoryCount)
        return;
    SceneListInfo *cat = &sceneInfo.listCategory[category];
    if (pos < 0 || cat->sceneOffsetStart + pos >= cat->sceneOffsetEnd)
        return;
    sceneInfo.activeCategory = category;
    sceneInfo.listPos        = cat->sceneOffsetStart + pos;
    webLoading               = 0;
    LoadScene();
    if (webMapPaused) {
        webMapPaused    = false;
        webMapPausedAck = false;
#if RETRO_PLATFORM != RETRO_LINUX
        ResumeSound();
#endif
    }
}

} // extern "C"
#endif
