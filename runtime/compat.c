/* Stand-ins for DQIX Enhanced features this project leaves out.
 *
 * The DS core (memory, graphics, sound, ARM7, wireless chip) came from DQIX
 * Enhanced, where it calls into features of that game: HD text, playing
 * together across the internet (sessions, the emulated air between consoles,
 * the network), the built-in Wi-Fi server, research mode, cheats, music
 * packs, save slots. None of them is part of the DQ IV port, so each hook
 * here does what the feature does when it is switched off: the wireless chip
 * sees no other console and no access point, every frame's input is the
 * player's own, the HD text layer never has any tags.
 *
 * Each of these should go from the core files over time; until then, this
 * file is the one list of them. */
#include <stdint.h>
#include <stdlib.h>
#include "nds.h"
#include "air.h"
#include "text_hd.h"
#include "snapshot.h"

/* ---- HD text (text_hd.c): never on, so every tx_* path is dead */
int g_tx_active, g_tx_any, g_tx_nlabels;
TxLabel* g_tx_labels;
TxTag* tx_vram_tags(const uint8_t* p) { (void)p; return NULL; }
TxInst* tx_inst_of(const TxTag* t) { (void)t; return NULL; }
uint32_t tx_inst_index(const TxInst* in) { (void)in; return 0; }
TxInst* tx_inst_at(uint32_t index) { (void)index; return NULL; }
TxInst* tx_inst_clone(const TxInst* src) { (void)src; return NULL; }
TxInst* tx_label_at(const uint8_t* t, int eng, int x, int y, int* dx, int* dy) { (void)t; (void)eng; (void)x; (void)y; (void)dx; (void)dy; return NULL; }
void tx_forget(uint32_t addr, int size) { (void)addr; (void)size; }
void tx_forget_changed(uint32_t addr, int size, uint32_t diff) { (void)addr; (void)size; (void)diff; }
void tx_copy(uint32_t dst, uint32_t src, int size) { (void)dst; (void)src; (void)size; }
void tx_frame_done(void) {}
void tx_debug_render(const char* path, int scale, int a_top) { (void)path; (void)scale; (void)a_top; }
int tx_tex_tagged(uint32_t p) { (void)p; return 0; }
int tx_tex_untagged(uint32_t p) { (void)p; return 0; }
void text_snap(Snap* s) { (void)s; }

/* ---- the air between consoles (air.c) and the network (net.c): nobody in range */
int air_active(void) { return 0; }
int air_index(void) { return 0; }
void air_init_from_env(void) {}
void air_reach(uint64_t tick, int listening) { (void)tick; (void)listening; }
void air_send(uint64_t rx_tick, int kind, int aid, uint32_t cmd_id, const uint8_t* data, int len) { (void)rx_tick; (void)kind; (void)aid; (void)cmd_id; (void)data; (void)len; }
int air_recv(uint64_t now, AirFrame* out) { (void)now; (void)out; return 0; }
void air_skip(uint64_t now) { (void)now; }
int air_take_reply(uint64_t now, uint32_t cmd_id, int aid, AirFrame* out) { (void)now; (void)cmd_id; (void)aid; (void)out; return 0; }

int net_recv(uint8_t* eth) { (void)eth; return 0; }
int net_send(const uint8_t* eth, int len) { (void)eth; return len; }
void net_enable(int on) { (void)on; }
void wfc_enable(int on, const char* dir) { (void)on; (void)dir; }
int wfc_enabled(void) { return 0; }
void wfc_frame(void) {}
void wfc_poll(void) {}

/* ---- sessions (session.c): one player, on this PC */
int session_hidden(void) { return 0; }
int session_running(void) { return 0; }
int session_requested(void) { return 0; }
void session_pre_boot(int argc, char** argv) { (void)argc; (void)argv; }
void session_boot(void) {}
uint32_t session_frame_input(uint64_t frame, uint32_t local) { (void)frame; return local; }
uint32_t session_pack(uint16_t keys, int touch, int x, int y) {      /* (the input-file format: keep as session.c has it) */
    if (x < 0) x = 0; if (x > 255) x = 255; if (y < 0) y = 0; if (y > 255) y = 255;
    return (uint32_t)(keys & 0x1FFF) | (touch ? 1u << 13 : 0) | (touch ? (uint32_t)x << 14 | (uint32_t)y << 22 : 0);
}
void session_unpack(uint32_t v, uint16_t* keys, int* touch, int* x, int* y) {
    *keys = (uint16_t)(v & 0x1FFF); *touch = (v >> 13) & 1;
    if (*touch) { *x = (int)((v >> 14) & 0xFF); *y = (int)((v >> 22) & 0xFF); }
}

/* ---- research mode, cheats, music packs, the card hook for mods */
int g_cov_on;
void research_cov_add(uint32_t addr, int arm7) { (void)addr; (void)arm7; }
void research_init(void) {}
void research_taint(const char* why) { (void)why; }
void research_places_tick(void) {}
uint32_t mod_cheats_out(uint32_t v) { return v; }
uint32_t mod_cheats_in(uint32_t v) { return v; }
void mod_card_overlay(uint32_t addr, uint32_t len, uint8_t* buf) { (void)addr; (void)len; (void)buf; }
void music_pxi(uint32_t v) { (void)v; }
void music_mix(int32_t* l, int32_t* r) { (void)l; (void)r; }
void music_stop_all(void) {}


/* ---- HD text's letters (text_hd_glyphs.c): none (gl_render.c asks for them) */
#include "text_hd_glyphs.h"
void txg_load_fonts(const char* dir) { (void)dir; }
int txg_render(int font, int index, uint8_t* cell) { (void)font; (void)index; (void)cell; return 0; }
int txg_texture_hd(uint32_t ti, uint32_t pl, const uint8_t* rgba, int w, int h, uint8_t* out) { (void)ti; (void)pl; (void)rgba; (void)w; (void)h; (void)out; return 0; }
void txg_forget_cells(void) {}
int txg_texture_label(uint32_t ti, uint32_t pl, const uint8_t* rgba, int w, int h, int label, int bx, int by, uint8_t* out) {
    (void)ti; (void)pl; (void)rgba; (void)w; (void)h; (void)label; (void)bx; (void)by; (void)out; return 0; }
int tx_tex_any(uint32_t teximage_param) { (void)teximage_param; return 0; }
int tx_label_texture(uint32_t teximage_param, int* bx, int* by) { (void)teximage_param; (void)bx; (void)by; return -1; }
