/* Party chat: what your companions say when you choose Talk with no one in front of you.
 *
 * The Japanese DS game has it; the European one was shipped with the feature cut short.
 * Its code still has everything around it (the Talk command opens the party chat menu,
 * which shows the chosen line in the game's own message window, and the game keeps
 * track of who you last spoke to, what you last picked up and which exit you came
 * through), and its card still holds the chat tables (data/PARAM/param_player_talk1-6.dat,
 * the same as in the Android version). Missing are two things:
 *
 *  - choosing the line: PartyTalk::setPartyTalkMessage always answers "There's no one
 *    there." Here it is wrapped (games/dqiv/<ver>/wrap.txt): the game's own function still
 *    runs first (it works out the floor and the party), then the line is chosen from the
 *    tables the way the Japanese game does it, with the game's own checks (story flags,
 *    who is walking or in the wagon, items, time of day, the person last spoken to);
 *  - the lines themselves (messages 500000-552999): the European card has only the
 *    Japanese text. The English text comes from the player's own Android version
 *    (main.obb: tools/extract_partychat.py copies its 46 files into data/partychat/ when
 *    the game is built). Those files are added after the end of the ROM in memory (the
 *    ROM file is never changed), and FS_OpenFile is wrapped so that a request for
 *    data/MESS/<language>/b05NNNNN.mpt opens them.
 *
 * Without data/partychat/ nothing here does anything: the game is exactly the European one.
 * The text is English whatever language the game is set to (the Android version has no
 * French, German, Spanish or Italian party chat).
 */
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cpu.h"
#include "nds.h"
#include "game_addrs.h"

/* ---- calling the game -------------------------------------------------------------- */

static uint32_t call(Cpu* c, uint32_t fn, uint32_t a0, uint32_t a1, uint32_t a2) {
    uint32_t save[16]; memcpy(save, c->r, sizeof save);
    c->r[0] = a0; c->r[1] = a1; c->r[2] = a2; c->r[14] = 0xFFFF0000u;
    dispatch_call(c, fn, 0xFFFF0000u);
    uint32_t r = c->r[0];
    memcpy(c->r, save, sizeof save);
    return r;
}

/* ---- the message files, after the end of the ROM ------------------------------------ */

typedef struct { uint32_t num, top, size; } VFile;   /* num: 500000 for b0500000.mpt */
static VFile g_vf[64];
static int g_nvf;
static int g_pc_on;                                   /* the lines are there: party chat works */
static uint32_t g_pc_print;                           /* a fingerprint of the lines (CRC-32 of the files), for bug reports */
static char g_last_choice[260];                       /* the last line chosen, for bug reports */

static VFile* vfile(uint32_t num) {
    for (int i = 0; i < g_nvf; i++) if (g_vf[i].num == num) return &g_vf[i];
    return NULL;
}

/* ---- the chat tables, read from the ROM --------------------------------------------- */

typedef struct {
    uint32_t pre_message, value[3], pick;
    uint16_t start, end, floor, document;
    uint8_t object1, object2, cond[3], speaker, b[7];
} Talk;
#define TALK_SIZE 44
static Talk* g_tab[6];
static int g_ntab[6];

static int name_eq(const uint8_t* a, int la, const char* b) {
    if ((int)strlen(b) != la) return 0;
    for (int i = 0; i < la; i++) if (tolower(a[i]) != tolower((unsigned char)b[i])) return 0;
    return 1;
}

/* A file on the card by its path: its start and end in the ROM (0 if it isn't there). */
static int rom_file(const char* path, uint32_t* start, uint32_t* end) {
    uint32_t fnt, fat; memcpy(&fnt, g_rom + 0x40, 4); memcpy(&fat, g_rom + 0x48, 4);
    uint32_t dir = 0xF000;
    while (*path) {
        const char* slash = strchr(path, '/');
        size_t len = slash ? (size_t)(slash - path) : strlen(path);
        char part[64]; if (len >= sizeof part) return 0;
        memcpy(part, path, len); part[len] = 0;
        uint32_t sub; uint16_t id; memcpy(&sub, g_rom + fnt + (dir & 0xFFF) * 8, 4); memcpy(&id, g_rom + fnt + (dir & 0xFFF) * 8 + 4, 2);
        uint32_t p = fnt + sub; int found = 0;
        while (p < g_rom_size && g_rom[p]) {
            int l = g_rom[p] & 0x7F, isdir = g_rom[p] & 0x80; p++;
            const uint8_t* nm = g_rom + p; p += (uint32_t)l;
            if (isdir) {
                uint16_t did; memcpy(&did, g_rom + p, 2); p += 2;
                if (slash && name_eq(nm, l, part)) { dir = did; found = 1; break; }
            } else {
                if (!slash && name_eq(nm, l, part)) {
                    memcpy(start, g_rom + fat + id * 8u, 4); memcpy(end, g_rom + fat + id * 8u + 4, 4);
                    return *end > *start && *end <= g_rom_size;
                }
                id++;
            }
        }
        if (!found) return 0;
        path = slash + 1;
    }
    return 0;
}

static void load_tables(void) {
    for (int t = 0; t < 6; t++) {
        char path[64]; snprintf(path, sizeof path, "data/PARAM/param_player_talk%d.dat", t + 1);
        uint32_t s, e;
        if (!rom_file(path, &s, &e) || e - s < 4) continue;
        int n = (int)((e - s - 4) / TALK_SIZE);
        g_tab[t] = calloc((size_t)n, sizeof(Talk));
        for (int i = 0; i < n; i++) {
            const uint8_t* r = g_rom + s + 4 + (size_t)i * TALK_SIZE;
            Talk* k = &g_tab[t][i];
            memcpy(&k->pre_message, r, 4); memcpy(k->value, r + 4, 12); memcpy(&k->pick, r + 16, 4);
            memcpy(&k->start, r + 20, 2); memcpy(&k->end, r + 22, 2); memcpy(&k->floor, r + 24, 2); memcpy(&k->document, r + 26, 2);
            k->object1 = r[28]; k->object2 = r[29]; memcpy(k->cond, r + 30, 3); k->speaker = r[33]; memcpy(k->b, r + 34, 7);
        }
        g_ntab[t] = n;
    }
}

/* Load data/partychat/b05*.mpt (or $DQIV_PARTYCHAT) after the end of the ROM in memory. */
void partychat_init(void) {
    const char* dir = getenv("DQIV_PARTYCHAT");
    if (!dir || !*dir) dir = "data/partychat";
    DIR* d = opendir(dir);
    if (!d) return;
    struct dirent* de;
    uint8_t* add = NULL; size_t addn = 0;
    while ((de = readdir(d)) && g_nvf < (int)(sizeof g_vf / sizeof g_vf[0])) {
        unsigned num; char tail[8];
        if (sscanf(de->d_name, "b%7u.%3s", &num, tail) != 2 || strcmp(tail, "mpt") || num < 500000 || num > 599999) continue;
        char path[512]; snprintf(path, sizeof path, "%s/%s", dir, de->d_name);
        FILE* f = fopen(path, "rb"); if (!f) continue;
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        if (n < 32) { fclose(f); continue; }
        size_t at = (addn + 511) & ~(size_t)511;
        add = realloc(add, at + (size_t)n);
        memset(add + addn, 0, at - addn);
        if (fread(add + at, 1, (size_t)n, f) != (size_t)n || memcmp(add + at, "MPT0", 4)) { fclose(f); continue; }
        fclose(f);
        g_vf[g_nvf++] = (VFile){ num, (uint32_t)at, (uint32_t)n };
        addn = at + (size_t)n;
    }
    closedir(d);
    if (!g_nvf) { free(add); return; }
    /* after the ROM, 512-aligned; the card reads go by these offsets */
    size_t base = (g_rom_size + 511) & ~(size_t)511;
    uint8_t* rom = malloc(base + addn);
    if (!rom) { free(add); g_nvf = 0; return; }
    memcpy(rom, g_rom, g_rom_size); memset(rom + g_rom_size, 0xFF, base - g_rom_size);
    memcpy(rom + base, add, addn); free(add);
    g_rom = rom; g_rom_size = base + addn;          /* (the original buffer may be the host's: left alone) */
    for (int i = 0; i < g_nvf; i++) g_vf[i].top += (uint32_t)base;
    load_tables();
    g_pc_on = g_ntab[0] > 0;
    {   uint32_t c = 0xFFFFFFFFu;
        for (size_t i = base; i < g_rom_size; i++) { c ^= g_rom[i]; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; }
        g_pc_print = ~c; }
    fprintf(stderr, "party chat: %d message files from %s, %d+%d+%d+%d+%d+%d lines in the tables\n", g_nvf, dir,
            g_ntab[0], g_ntab[1], g_ntab[2], g_ntab[3], g_ntab[4], g_ntab[5]);
}

/* ---- FS_OpenFile(file, path): the message files ------------------------------------- */

void wrap_fs_open_file_orig(Cpu* c);
void wrap_fs_open_file(Cpu* c) {
    if (!g_nvf) { wrap_fs_open_file_orig(c); return; }
    uint32_t file = c->r[0], path = c->r[1];
    char s[96]; int n = 0;
    while (n < (int)sizeof s - 1 && (s[n] = (char)mem_read8(path + (uint32_t)n))) n++;
    s[n] = 0;
    /* data/MESS/<xx>/bNNNNNNN.mpt */
    const char* p = s; if (*p == '/') p++;
    unsigned num; char tail[8];
    VFile* v = NULL;
    if (n < (int)sizeof s - 1 && !strncasecmp(p, "data/MESS/", 10) && p[12] == '/'
        && sscanf(p + 13, "b%7u.%3s", &num, tail) == 2 && !strcasecmp(tail, "mpt")) v = vfile(num);
    if (!v) { wrap_fs_open_file_orig(c); return; }
    /* Open the Japanese file of the same name (on the card, so FS sets the file up as usual),
     * then point it at our English one. */
    uint32_t lang = path + (uint32_t)(p + 10 - s);
    uint8_t l0 = mem_read8(lang), l1 = mem_read8(lang + 1);
    mem_write8(lang, 'J'); mem_write8(lang + 1, 'A');
    wrap_fs_open_file_orig(c);
    mem_write8(lang, l0); mem_write8(lang + 1, l1);
    if (c->r[0]) {                                   /* FSFile: prop.file.top, bottom, pos */
        mem_write32(file + 0x24, v->top);
        mem_write32(file + 0x28, v->top + v->size);
        mem_write32(file + 0x2C, v->top);
    }
}

/* ---- PartyTalk::setPartyTalkMessage(this): choosing the line ------------------------- */

/* cmn::PartyTalk (one of it, the game's singleton) */
enum {
    PT_MESSAGES = 0x008,           /* 10 x { count, message, yesno, yes count, no count, member, added count } */
    PT_COUNT = 0x120, PT_CHOSEN = 0x124,
    PT_SAVED = 0x128, PT_SAVED_N = 0x178,          /* lines said lately (20): not said again soon */
    PT_PRE = 0x17C, PT_PRE_N = 0x1A4,              /* messages of the people spoken to lately (10) */
    PT_SAME_PLACE = 0x1A8, PT_FLOOR = 0x1AC, PT_OBJECT = 0x1B0, PT_EXIT = 0x1B4, PT_ITEM = 0x1B8,
    PT_OUTSIDE = 0x1BC, PT_SAVE_FLAG = 0x1C0, PT_FOUND = 0x1C4, PT_CH6 = 0x1C8,
};
#define MSG(i, f) (self + PT_MESSAGES + (uint32_t)(i) * 28u + (f) * 4u)
enum { M_COUNT, M_MESSAGE, M_YESNO, M_YES, M_NO, M_MEMBER, M_ADDED };

/* PlayerStatus: +8 HaveStatusInfo, +0x4c member number, +0x50 sex, +0x5d travels without fighting, +0x78 items */
static uint32_t g_party;
static uint32_t member(Cpu* c, int i) { return call(c, ga_fn_party_member, g_party, (uint32_t)i, 0); }
static int is_dead(Cpu* c, uint32_t m) { return call(c, ga_fn_is_dead, m + 8, 0, 0) != 0; }
static int member_no(Cpu* c, uint32_t m) { return mem_read16(m + 0x4C); }
static int npc(uint32_t m) { return mem_read8(m + 0x5D) != 0; }
static void normal_mode(Cpu* c) { call(c, ga_fn_party_normal_mode, g_party, 0, 0); }
static int party_count(Cpu* c) { return (int)call(c, ga_fn_party_count, g_party, 0, 0); }

static int flag(uint32_t set, uint32_t i) { return (mem_read32(set + (i >> 5) * 4) >> (i & 31)) & 1; }

static int has_item(Cpu* c, uint32_t item) {
    call(c, ga_fn_party_player_mode, g_party, 0, 0);
    int have = 0, n = party_count(c);
    for (int i = 0; i < n; i++) if (call(c, ga_fn_has_item, member(c, i) + 0x78, item, 0)) have = 1;
    if (call(c, ga_fn_has_item, ga_party_item_sack, item, 0)) have = 1;
    normal_mode(c);
    return have;
}

static int transformed(Cpu* c) {
    int r = call(c, ga_fn_henge_is_monster, ga_henge_manager, 0, 0) != 0;
    normal_mode(c);                                  /* (it leaves the party in another mode) */
    return r;
}

/* 1: walking and alive; 2, 3: in the wagon or dead (3 also: not in the party); 4: alive; 5: walking but dead */
static int member_is(Cpu* c, int no, int want) {
    normal_mode(c);
    int i = (int)call(c, ga_fn_party_sort_index, g_party, (uint32_t)no, 0);
    if (i < 0) return want == 3;
    int dead = is_dead(c, member(c, i));
    int out = call(c, ga_fn_party_outside, g_party, (uint32_t)i, 0) == 1;
    switch (want) {
    case 1: return out && !dead;
    case 2: case 3: return !out || dead;
    case 4: return !dead;
    case 5: return out && dead;
    }
    return 0;
}

static int condition(Cpu* c, uint32_t self, int kind, uint32_t value) {
    switch (kind) {
    case 1: return flag(ga_area_flags, value);
    case 2: return !flag(ga_area_flags, value);
    case 3: return flag(ga_local_flags, value);
    case 4: return !flag(ga_local_flags, value);
    case 5: return flag(ga_global_flags, value);
    case 6: return !flag(ga_global_flags, value);
    case 7: return has_item(c, value);
    case 8: return !has_item(c, value);
    case 9: return call(c, ga_fn_party_player_index, g_party, 0, 0) == value;
    case 10: return mem_read8(member(c, 0) + 0x50) == 0;
    case 11: return mem_read8(member(c, 0) + 0x50) == 1;
    case 12: return mem_read32(self + PT_EXIT) == value;
    case 13: return 5 - (int)mem_read8(ga_counter_info + 8 + 2) == (int)value;   /* days left on counters 2 and 3 */
    case 14: return 5 - (int)mem_read8(ga_counter_info + 8 + 3) == (int)value;
    case 15: return transformed(c);
    case 16: case 17: return !transformed(c);
    case 18: return mem_read32(self + PT_ITEM) == value;
    }
    return 0;
}

/* document: under 11, how many messages; under 1000, a question (messages, yes, no);
 * else a member who adds more when walking (thousands), with the counts. */
static void pick(uint32_t self, uint32_t line, unsigned doc) {
    if (mem_read32(self + PT_SAME_PLACE) == 3) return;          /* said enough here: the same lines again would be dull */
    int saved = (int)mem_read32(self + PT_SAVED_N);
    for (int i = 0; i < saved && i < 20; i++) if (mem_read32(self + PT_SAVED + (uint32_t)i * 4) == line) return;
    int k = (int)mem_read32(self + PT_COUNT);
    if (k >= 10) return;
    mem_write32(MSG(k, M_MESSAGE), line);
    if (doc >= 1000) {
        int who = (int)(doc / 1000); if (doc >= 10000) who -= 10;
        mem_write32(MSG(k, M_MEMBER), (unsigned)(who - 1) < 9 ? (uint32_t)who : 0);
        mem_write32(MSG(k, M_COUNT), doc % 100 / 10);
        mem_write32(MSG(k, M_ADDED), doc % 10);
    } else if (doc >= 11) {
        mem_write32(MSG(k, M_YESNO), 1);
        mem_write32(MSG(k, M_COUNT), doc / 100);
        mem_write32(MSG(k, M_YES), doc % 100 / 10);
        mem_write32(MSG(k, M_NO), doc % 10);
    } else {
        mem_write32(MSG(k, M_COUNT), doc % 10);
    }
    mem_write32(self + PT_COUNT, (uint32_t)k + 1);
    mem_write32(self + PT_SAVE_FLAG, 1);
    mem_write32(self + PT_FOUND, 1);
}

static void choose(Cpu* c, uint32_t self, int table) {
    if (!g_tab[table]) return;
    int floor = (int)mem_read32(self + PT_FLOOR), outside = (int)mem_read32(self + PT_OUTSIDE);
    int tz = (int)mem_read32(ga_stage_status + 0xB4);           /* 1 morning, 2 day, 3 evening, 4 night */
    if (tz == 1) tz = 4; else if (tz == 3) tz = 2;
    int pre_n = (int)mem_read32(self + PT_PRE_N), object = (int)mem_read32(self + PT_OBJECT);
    /* members by bit field: { byte, shift, member }; the hero (1 or 2) separately */
    static const uint8_t who[][3] = { {1,0,1},{1,3,2},{2,0,3},{2,3,4},{3,0,5},{3,3,6},{4,0,7},{4,3,8},{5,0,9},{5,3,0x19},{6,0,0x15} };
    for (int prio = 0; prio < 14 && !mem_read32(self + PT_FOUND); prio++) {
        for (int i = 0; i < g_ntab[table]; i++) {
            const Talk* t = &g_tab[table][i];
            if (t->floor != floor || ((t->b[6] >> 3) & 15) != prio) continue;
            if (!flag(ga_area_flags, t->start)) continue;
            if (t->end != 0xFFFF && flag(ga_area_flags, t->end)) continue;
            if ((t->b[0] & 7) && (t->b[0] & 7) != tz) continue;
            if (t->object1 != 0xFF && t->object1 != object && t->object2 != object) continue;
            if (t->pre_message) {
                int heard = 0;
                for (int j = 0; j < pre_n && j < 10; j++) if (mem_read32(self + PT_PRE + (uint32_t)j * 4) == t->pre_message) heard = 1;
                if (!heard) continue;
            }
            int ok = 1;
            for (int j = 0; j < 3 && ok && t->cond[j]; j++) ok = condition(c, self, t->cond[j], t->value[j]);
            if (!ok) continue;
            if (t->speaker) {                         /* the one who says it must be with you */
                int here = 0;
                for (int j = 0; j < outside; j++) {
                    uint32_t m = member(c, j);
                    if (member_no(c, m) == t->speaker && (!is_dead(c, m) || npc(m))) here = 1;
                }
                if (t->speaker == 0x18 && member_no(c, member(c, party_count(c) - 1)) == 0x18) here = 1;
                if (!here) continue;
            }
            int hero = (t->b[0] >> 3) & 7;
            if (hero && !member_is(c, 1, hero) && !member_is(c, 2, hero)) continue;
            for (unsigned j = 0; j < sizeof who / sizeof who[0] && ok; j++) {
                int want = (t->b[who[j][0]] >> who[j][1]) & 7;
                if (want && !member_is(c, who[j][2], want)) ok = 0;
            }
            if (!ok || !t->document) continue;
            pick(self, t->pick, t->document);
            if (mem_read32(self + PT_COUNT) == 10) return;
        }
    }
}

static void say(uint32_t self, uint32_t message) {
    mem_write32(MSG(0, M_COUNT), 1);
    mem_write32(MSG(0, M_MESSAGE), message);
}

void wrap_party_talk_message_orig(Cpu* c);
void wrap_party_talk_message(Cpu* c) {
    uint32_t self = c->r[0];
    wrap_party_talk_message_orig(c);                 /* the floor, the party, and "There's no one there." */
    if (!g_pc_on) return;
    uint32_t save[16]; memcpy(save, c->r, sizeof save);
    g_party = ga_party_status;
    mem_write32(MSG(0, M_COUNT), 0); mem_write32(MSG(0, M_MESSAGE), 0);
    normal_mode(c);
    int chapter = (int)mem_read32(ga_story_status + 4), k = 0;
    int count = party_count(c), outside = (int)mem_read32(self + PT_OUTSIDE);
    const char* force = getenv("DQIV_PCFORCE");      /* tests: this message, whatever the tables say */
    if (force && *force) { say(self, (uint32_t)strtoul(force, NULL, 0)); goto out; }
    const char* test = getenv("DQIV_PCTEST");        /* tests: as if in this chapter, with company */
    if (test && *test) goto choose_line;
    if (count == 1) { say(self, 802199); goto logged; }               /* "You're on your own." */
    int awake = 0;
    for (int i = 0; i < outside; i++) {
        uint32_t m = member(c, i);
        if (!is_dead(c, m) || npc(m)) awake++;
    }
    if (call(c, ga_fn_game_part, ga_global_dq4, 12, 0) == 1 && call(c, ga_fn_town_is_rozari, call(c, ga_fn_town_stage, 0, 0, 0), 0, 0) == 1
        && member_no(c, member(c, count - 1)) == 0x18) awake++;
    if (awake <= 1) { say(self, 802201); goto logged; }               /* no one able to answer */

choose_line:;
    if (test && *test) chapter = atoi(test);
    if (test && strchr(test, ',')) {                 /* "chapter,floor,flag+flag,member+member" (tests only) */
        char tb[128]; snprintf(tb, sizeof tb, "%s", test);
        char* f[4] = {0}; int nf = 0;
        for (char* t = strtok(tb, ","); t && nf < 4; t = strtok(NULL, ",")) f[nf++] = t;
        if (f[1]) mem_write32(self + PT_FLOOR, (uint32_t)strtoul(f[1], NULL, 0));
        if (f[2]) for (char* t = f[2]; *t; ) { uint32_t i = (uint32_t)strtoul(t, &t, 0); mem_write32(ga_area_flags + (i >> 5) * 4, mem_read32(ga_area_flags + (i >> 5) * 4) | 1u << (i & 31)); if (*t) t++; }
        if (f[3]) for (char* t = f[3]; *t; ) { uint32_t m = (uint32_t)strtoul(t, &t, 0); normal_mode(c); if ((int)call(c, ga_fn_party_sort_index, g_party, m, 0) < 0) call(c, ga_fn_party_add, g_party, m, 0); if (*t) t++; }
        normal_mode(c);
        mem_write32(self + PT_OUTSIDE, call(c, ga_fn_party_outside_count, g_party, 0, 0));
        outside = (int)mem_read32(self + PT_OUTSIDE);
    }
    if (chapter >= 1 && chapter <= 6) {
        choose(c, self, chapter <= 4 ? chapter - 1 : 4);
        if (chapter == 6) { mem_write32(self + PT_CH6, 1); choose(c, self, 5); }
    }
    k = (int)mem_read32(self + PT_COUNT);
    if (!(chapter == 6 && !mem_read32(self + PT_CH6)) && k == 0) {
        /* nothing to say: the dog, the horse, or silence */
        uint32_t m = 0;
        for (int i = 0; i < outside; i++) if (call(c, ga_fn_party_player_index, g_party, (uint32_t)i, 0) == 0xF) { m = 512102; break; }
        if (!m) m = call(c, ga_fn_party_carriage_on, g_party, 0, 0) ? 524434 : 802267;
        say(self, m);
    }
    if (k) {
        uint32_t chosen = call(c, ga_fn_random, (uint32_t)k, 0, 0);
        mem_write32(self + PT_CHOSEN, chosen);
        if (mem_read32(self + PT_SAVE_FLAG)) {
            uint32_t line = mem_read32(MSG(chosen, M_MESSAGE));
            int n = (int)mem_read32(self + PT_SAVED_N);
            if (n >= 20) {
                for (int i = 0; i < 19; i++) mem_write32(self + PT_SAVED + (uint32_t)i * 4, mem_read32(self + PT_SAVED + (uint32_t)(i + 1) * 4));
                mem_write32(self + PT_SAVED + 19 * 4, line);
            } else {
                mem_write32(self + PT_SAVED + (uint32_t)n * 4, line);
                mem_write32(self + PT_SAVED_N, (uint32_t)n + 1);
            }
            mem_write32(self + PT_SAME_PLACE, mem_read32(self + PT_SAME_PLACE) + 1);
        }
    }
logged:
    {   /* in every bug report (the log's last lines); on the console too with DQIV_PCLOG */
        char line[200];
        snprintf(line, sizeof line, "party chat: chapter %d floor %#x object %d -> %d lines, says %u (x%u)\n", chapter, mem_read32(self + PT_FLOOR),
                 (int)mem_read32(self + PT_OBJECT), k, mem_read32(MSG(mem_read32(self + PT_CHOSEN), M_MESSAGE)), mem_read32(MSG(mem_read32(self + PT_CHOSEN), M_COUNT)));
        if (getenv("DQIV_PCLOG")) fputs(line, stderr);
        char tagged[240]; snprintf(tagged, sizeof tagged, "[f%llu] %s", (unsigned long long)g_frame, line);
        report_log_line(tagged);
        snprintf(g_last_choice, sizeof g_last_choice, "frame %llu: %s", (unsigned long long)g_frame, line);
    }
out:
    memcpy(c->r, save, sizeof save);
}

/* ---- B while walking about: party chat ------------------------------------------------ */

/* window::NormalControl::execute(this) runs every frame you can walk. Before the game looks at
 * Y (map) and X (menu), B there now asks for the party chat phase, the one the Talk command
 * uses when no one is in front of you. Only when the game would take a button itself (no part
 * changing, no battle starting, the player free, no message open) and only when it also ran on
 * the frame before: the B that closes a menu or a message doesn't start a chat. */
#define PHASE_PARTY_TALK 0x100u
#define PAD_B 0x2u
void wrap_field_control_orig(Cpu* c);
void wrap_field_control(Cpu* c) {
    static uint64_t last;
    int walking = last + 1 == g_frame;
    last = g_frame;
    if (g_pc_on && walking) {
        uint32_t self = c->r[0];
        uint32_t save[16]; memcpy(save, c->r, sizeof save);
        int go = mem_read32(ga_global_status + 0x24) == 0
              && !call(c, ga_fn_is_encounted, call(c, ga_fn_encount, 0, 0, 0), 0, 0)
              && !call(c, ga_fn_player_locked, self, 0, 0)
              && mem_read32(self + 8) != 1
              && (call(c, ga_fn_pad_edge, ga_pad, 0, 0) & PAD_B)
              && (mem_read32(mem_read32(ga_input_permit_ptr)) & PHASE_PARTY_TALK)
              && call(c, ga_fn_fade_done, ga_global_fade, 0, 0);
        if (go) {
            call(c, ga_fn_go_next, self, PHASE_PARTY_TALK, 0);
            memcpy(c->r, save, sizeof save);
            return;
        }
        memcpy(c->r, save, sizeof save);
    }
    wrap_field_control_orig(c);
}

/* ---- voice blips -------------------------------------------------------------------- */

/* ui_MsgAddId(message) adds a line to the message window. Its blips come from a queue the
 * caller fills; the party chat menu leaves it on "automatic" (0x39), and automatic picks a
 * voice from the speaker's name (Torneko, Meena...) and is silent for everyone else. The
 * lines themselves say which voice they want (@c1@ high, @c2@ normal, @c3@ low; put there by
 * tools/extract_partychat.py), which the game reads and doesn't use. Here a party chat line
 * on "automatic" gets its own voice, the way scbroede's patcher does it for the USA ROM. */
static int line_voice(uint32_t id) {
    VFile* v = vfile(id / 1000 * 1000);
    if (!v) return 0;
    const uint8_t* d = g_rom + v->top;
    uint32_t first, hs, isz; memcpy(&first, d + 8, 4); memcpy(&hs, d + 20, 4); memcpy(&isz, d + 24, 4);
    if (hs + isz > v->size) return 0;
    for (uint32_t i = 0; i + 6 <= isz; i += 6) {
        uint16_t off, len, at; memcpy(&off, d + hs + i, 2); memcpy(&len, d + hs + i + 2, 2); memcpy(&at, d + hs + i + 4, 2);
        if (first + off != id) continue;
        uint32_t a = hs + isz + at * 4u;
        if (a + len > v->size) return 0;
        for (uint32_t j = a; j + 3 < a + len; j++)
            if (d[j] == '@' && d[j + 1] == 'c' && d[j + 2] >= '1' && d[j + 2] <= '3' && d[j + 3] == '@') return d[j + 2];
        return 0;
    }
    return 0;
}

void wrap_msg_add_orig(Cpu* c);
void wrap_msg_add(Cpu* c) {
    uint32_t id = c->r[0];
    if (!g_pc_on || id < 500000 || id > 599999) { wrap_msg_add_orig(c); return; }
    uint32_t cur = mem_read32(ga_msg_sound_cur), slot = ga_msg_sound_queue + cur;
    int voice = mem_read8(slot) == 0x39 ? line_voice(id) : 0;
    if (!voice) { wrap_msg_add_orig(c); return; }
    mem_write8(slot, (uint8_t)voice);                /* this line only: the game takes it from the queue */
    wrap_msg_add_orig(c);
    mem_write8(slot, 0x39);
    mem_write32(ga_msg_sound_cur, cur);
}

/* ---- bug reports: where the game is ---------------------------------------------------- */

static void game_info(FILE* f) {
    fprintf(f, "chapter: %u\n", mem_read32(ga_story_status + 4));
    fprintf(f, "party chat: %s", g_pc_on ? "on" : "off (no data/partychat)");
    if (g_pc_on) fprintf(f, ", %d files, fingerprint %08x", g_nvf, g_pc_print);
    fprintf(f, "\n");
    if (g_last_choice[0]) fprintf(f, "last party chat: %s", g_last_choice);
}
void (*g_report_game)(FILE* f) = game_info;
