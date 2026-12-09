#include "world/level/storage/chunk_storage.h"
#include "platform/power.h"
#include "world/level/storage/region_file.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <pspkernel.h>
#include <dirent.h>
#include <pspthreadman.h>

#define STORAGE_LOG 0
#if STORAGE_LOG
#define LOGI printf
#else
#define LOGI(...) ((void)0)
#endif

static const int CH_BLOCKS = 16 * 16 * 128;
static const int CH_NIBBLE = CH_BLOCKS / 2;
static const int CH_COLS   = 256;
static const int CH_PAYLOAD = CH_BLOCKS + CH_NIBBLE * 3 + CH_COLS;
static const int OFF_DATA = CH_BLOCKS;
static const int OFF_SKY  = OFF_DATA + CH_NIBBLE;
static const int OFF_BLK  = OFF_SKY  + CH_NIBBLE;
static const int OFF_UPD  = OFF_BLK  + CH_NIBBLE;

static const char CH_MAGIC[4] = { 'M', 'P', 'S', 'P' };
static const int CH_TR_FLAGS = CH_PAYLOAD + 4;
static const int CH_TR_CRC   = CH_PAYLOAD + 8;
static const int CH_TRAILER  = 12;
static const int CH_RECORD   = CH_PAYLOAD + CH_TRAILER;
static const unsigned char CH_TR_UNPOPULATED = 0x01;

static unsigned int crc32(const unsigned char* p, int n) {
    unsigned int c = 0xFFFFFFFFu;
    for (int i = 0; i < n; i++) {
        c ^= p[i];
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (unsigned int)(-(int)(c & 1)));
    }
    return ~c;
}

static bool trailerOk(const unsigned char* buf, int len) {
    return len >= CH_RECORD && memcmp(buf + CH_PAYLOAD, CH_MAGIC, 4) == 0;
}

static inline int chunkIdx(int lx, int lz, int y) { return (lx << 11) | (lz << 7) | y; }
static inline void nibSet(unsigned char* base, int idx, int v) {
    unsigned char& b = base[idx >> 1];
    if (idx & 1) b = (b & 0x0F) | ((v & 0x0F) << 4);
    else         b = (b & 0xF0) | (v & 0x0F);
}
static inline int nibGet(const unsigned char* base, int idx) {
    unsigned char b = base[idx >> 1];
    return (idx & 1) ? (b >> 4) & 0x0F : b & 0x0F;
}

unsigned int g_chunkCrcFails = 0;

#define REGION_CACHE 4

struct OpenRegion {
    RegionFile* rf;
    int rx, rz;
    bool valid;
};
static OpenRegion s_cache[REGION_CACHE];
static int  s_next = 0;
static char s_dir[256];
static bool s_haveDir = false;

static unsigned char* s_payload = 0;
static void chunkStorageFreeZ();

static inline int regionOf(int c) { return c >> 5; }

static void regionPath(char* out, size_t n, int rx, int rz) {

    if (rx == 0 && rz == 0) snprintf(out, n, "%s/chunks.dat", s_dir);
    else                    snprintf(out, n, "%s/r.%d.%d.dat", s_dir, rx, rz);
}

static bool s_unreachable = false;
static unsigned int s_probedAt = 0;

bool chunkStorageUnreachable() { return s_unreachable; }

static void probeStick() {
    unsigned int now = sceKernelGetSystemTimeLow();
    if (s_probedAt && (unsigned int)(now - s_probedAt) < 500000u) return;
    s_probedAt = now ? now : 1;

    char root[320];
    snprintf(root, sizeof(root), "%s", s_dir);
    size_t n = strlen(root);
    while (n > 1 && (root[n - 1] == '/' || root[n - 1] == '\\')) root[--n] = 0;
    while (n > 1 && root[n - 1] != '/' && root[n - 1] != '\\') root[--n] = 0;
    if (n == 0) return;

    DIR* d = opendir(root);
    if (d) { closedir(d); s_unreachable = false; }
    else    s_unreachable = true;
}

static RegionFile* regionFor(int cx, int cz, bool create) {
    if (!s_haveDir) return 0;
    int rx = regionOf(cx), rz = regionOf(cz);
    for (int i = 0; i < REGION_CACHE; i++)
        if (s_cache[i].valid && s_cache[i].rx == rx && s_cache[i].rz == rz)
            return s_cache[i].rf;

    char path[320];
    regionPath(path, sizeof(path), rx, rz);
    if (!create) {
        FILE* f = fopen(path, "rb");

        if (!f) { probeStick(); return 0; }
        fclose(f);
    }

    OpenRegion* slot = &s_cache[s_next];
    s_next = (s_next + 1) % REGION_CACHE;
    if (slot->valid) { delete slot->rf; slot->rf = 0; slot->valid = false; }

    RegionFile* rf = new (std::nothrow) RegionFile(path);
    if (!rf) return 0;
    if (!rf->open()) { delete rf; return 0; }
    slot->rf = rf; slot->rx = rx; slot->rz = rz; slot->valid = true;
    s_unreachable = false;
    return rf;
}

static SceUID s_lock = -1;
static void storageLock() {
    if (s_lock < 0) s_lock = sceKernelCreateSema("mcChunkStore", 0, 1, 1, NULL);
    if (s_lock >= 0) sceKernelWaitSema(s_lock, 1, NULL);
}
static void storageUnlock() {
    if (s_lock >= 0) sceKernelSignalSema(s_lock, 1);
}

namespace { struct StorageGuard {
    StorageGuard()  { storageLock(); }
    ~StorageGuard() { storageUnlock(); }
    PowerHold hold;
}; }

void chunkStorageInit(const char* absDir) {
    chunkStorageShutdown();
    snprintf(s_dir, sizeof(s_dir), "%s", absDir);
    s_haveDir = true;
}

void chunkStorageShutdown() {
    StorageGuard guard;
    for (int i = 0; i < REGION_CACHE; i++) {
        if (s_cache[i].valid) delete s_cache[i].rf;
        s_cache[i].rf = 0; s_cache[i].valid = false;
    }
    s_next = 0;
    s_haveDir = false;
    free(s_payload); s_payload = 0;
    chunkStorageFreeZ();
}

void chunkStorageDropOpenFiles() {
    StorageGuard guard;
    for (int i = 0; i < REGION_CACHE; i++) {
        if (s_cache[i].valid) delete s_cache[i].rf;
        s_cache[i].rf = 0; s_cache[i].valid = false;
    }
    s_next = 0;

}

bool chunkStorageHasSave(const char* absDir) {

    char path[320];
    snprintf(path, sizeof(path), "%s/chunks.dat", absDir);
    FILE* f = fopen(path, "rb");
    if (f) { fclose(f); return true; }
    return false;
}

static unsigned char* payload() {
    if (!s_payload) s_payload = (unsigned char*)malloc(CH_RECORD);
    return s_payload;
}

// --- Compressed records -----------------------------------------------------
// A raw record is ~86KB. That was fine for a fixed 16x16-chunk world, but an
// infinite one keeps every chunk the player has ever passed, so chunks outside
// the original 0..15 square are stored zlib-compressed (typically ~8-15KB):
//
//   "MPSZ" | u32 rawLen (LE) | zlib stream of the raw record
//
// Chunks inside 0..15 stay raw so chunks.dat still opens in MCPE and in older
// MCPSP builds. A raw record can never be mistaken for a compressed one: it is
// always CH_RECORD bytes (or the bare MCPE layout) and starts with the y=0..3
// block ids of column 0, which are never 'M','P','S','Z' in a real world.
// Small zlib windows keep deflate's working memory near 32KB on the PSP.
#include <zlib.h>

static const char CH_ZMAGIC[4] = { 'M', 'P', 'S', 'Z' };
static const int  CH_ZHDR = 8;
static const int  Z_WBITS = 12, Z_MEMLEVEL = 5;

static unsigned char* s_zbuf = 0;
static int            s_zcap = 0;

static void chunkStorageFreeZ() { free(s_zbuf); s_zbuf = 0; s_zcap = 0; }

static inline bool chunkStoredRaw(int cx, int cz) {
    return cx >= 0 && cz >= 0 && cx < 16 && cz < 16;
}

// Compresses buf[0..n) into s_zbuf; returns the record length or 0 on failure.
static int chunkCompress(const unsigned char* buf, int n) {
    const int cap = CH_ZHDR + (int)compressBound((uLong)n);
    if (s_zcap < cap) {
        free(s_zbuf);
        s_zbuf = (unsigned char*)malloc(cap);
        s_zcap = s_zbuf ? cap : 0;
        if (!s_zbuf) return 0;
    }
    z_stream zs; memset(&zs, 0, sizeof(zs));
    if (deflateInit2(&zs, Z_BEST_SPEED, Z_DEFLATED, Z_WBITS, Z_MEMLEVEL, Z_DEFAULT_STRATEGY) != Z_OK)
        return 0;
    zs.next_in = (Bytef*)buf;            zs.avail_in = (uInt)n;
    zs.next_out = s_zbuf + CH_ZHDR;      zs.avail_out = (uInt)(cap - CH_ZHDR);
    const int rc = deflate(&zs, Z_FINISH);
    const int out = (int)zs.total_out;
    deflateEnd(&zs);
    if (rc != Z_STREAM_END) return 0;
    memcpy(s_zbuf, CH_ZMAGIC, 4);
    for (int i = 0; i < 4; i++) s_zbuf[4 + i] = (unsigned char)((unsigned int)n >> (i * 8));
    return CH_ZHDR + out;
}

// If buf holds a compressed record, replaces it with the inflated one (new[]'d,
// like RegionFile::readChunk's) and returns true; false on corruption.
static bool chunkMaybeInflate(unsigned char** buf, int* len) {
    if (*len < CH_ZHDR || *len >= CH_RECORD || memcmp(*buf, CH_ZMAGIC, 4) != 0) return true;
    unsigned int raw = 0;
    for (int i = 0; i < 4; i++) raw |= (unsigned int)(*buf)[4 + i] << (i * 8);
    if (raw == 0 || raw > (unsigned int)CH_RECORD) return false;
    unsigned char* out = new (std::nothrow) unsigned char[raw];
    if (!out) return false;
    z_stream zs; memset(&zs, 0, sizeof(zs));
    if (inflateInit2(&zs, Z_WBITS) != Z_OK) { delete[] out; return false; }
    zs.next_in = *buf + CH_ZHDR;   zs.avail_in = (uInt)(*len - CH_ZHDR);
    zs.next_out = out;             zs.avail_out = raw;
    const int rc = inflate(&zs, Z_FINISH);
    const bool ok = rc == Z_STREAM_END && zs.total_out == raw;
    inflateEnd(&zs);
    if (!ok) { delete[] out; return false; }
    delete[] *buf;
    *buf = out; *len = (int)raw;
    return true;
}

bool chunkStorageLoad(World* w, int cx, int cz, bool* outGotLight, bool* outPopulated) {
    if (outGotLight) *outGotLight = true;
    if (outPopulated) *outPopulated = true;

    StorageGuard guard;
    RegionFile* rf = regionFor(cx, cz, false);
    if (!rf) return false;

    unsigned char* buf = NULL;
    int len = 0;
    if (!rf->readChunk(cx & 31, cz & 31, &buf, &len)) return false;
    if (!chunkMaybeInflate(&buf, &len)) {
        LOGI("chunkStorage: chunk %d,%d does not inflate -- regenerating\n", cx, cz);
        g_chunkCrcFails++;
        delete[] buf;
        return false;
    }
    if (len < OFF_DATA + CH_NIBBLE) { delete[] buf; return false; }

    bool haveTrailer = trailerOk(buf, len);
    unsigned int stored = 0;
    if (haveTrailer)
        for (int i = 0; i < 4; i++) stored |= (unsigned int)buf[CH_TR_CRC + i] << (i * 8);
    if (stored) {
        if (stored != crc32(buf, CH_PAYLOAD)) {
            LOGI("chunkStorage: chunk %d,%d fails its checksum -- regenerating\n", cx, cz);
            g_chunkCrcFails++;
            delete[] buf;
            return false;
        }
    }

    if (len < OFF_UPD && outGotLight) *outGotLight = false;

    if (outPopulated && haveTrailer && (buf[CH_TR_FLAGS] & CH_TR_UNPOPULATED))
        *outPopulated = false;

    for (int lx = 0; lx < 16; lx++) {
        for (int lz = 0; lz < 16; lz++) {
            int gx = cx * 16 + lx, gz = cz * 16 + lz;
            int dstBase = chunkIdx(lx, lz, 0);

            blockColumnPut(w, gx, gz, buf + dstBase);

            worldDataColumnPut(w, gx, gz, buf + OFF_DATA + (dstBase >> 1));
            for (int y = 0; y < 128; y++) {

                if (buf[dstBase + y] == BLOCK_ORE_REDSTONE_LIT)
                    worldScheduleTick(w, gx, y, gz, BLOCK_ORE_REDSTONE_LIT, 30);
            }
        }
    }
    delete[] buf;
    return true;
}

bool chunkStorageSave(World* w, int cx, int cz) {
    StorageGuard guard;
    RegionFile* rf = regionFor(cx, cz, true);
    if (!rf) return false;
    unsigned char* buf = payload();
    if (!buf) { LOGI("chunkStorage: no room for the save buffer\n"); return false; }

    memset(buf, 0, CH_RECORD);
    for (int lx = 0; lx < 16; lx++) {
        for (int lz = 0; lz < 16; lz++) {
            int gx = cx * 16 + lx, gz = cz * 16 + lz;
            int dstBase = chunkIdx(lx, lz, 0);

            blockColumnGet(w, gx, gz, buf + dstBase);

            worldDataColumnGet(w, gx, gz, buf + OFF_DATA + (dstBase >> 1));
        }
    }

    for (int y = 0; y < 128; y++) {
        bool skyDark = lightPlaneAllDark(w, 0, cx * 16, y, cz * 16);
        bool blkDark = lightPlaneAllDark(w, 1, cx * 16, y, cz * 16);
        if (skyDark && blkDark) continue;
        for (int lx = 0; lx < 16; lx++) {
            for (int lz = 0; lz < 16; lz++) {
                int gx = cx * 16 + lx, gz = cz * 16 + lz;
                int idx = chunkIdx(lx, lz, y);
                if (!skyDark) nibSet(buf + OFF_SKY, idx, lightSkyGet(w, gx, y, gz));
                if (!blkDark) nibSet(buf + OFF_BLK, idx, lightBlockGet(w, gx, y, gz));
            }
        }
    }
    memcpy(buf + CH_PAYLOAD, CH_MAGIC, 4);
    if (!worldSlot(w, cx, cz)->terrainPopulated) buf[CH_TR_FLAGS] = CH_TR_UNPOPULATED;
    unsigned int crc = crc32(buf, CH_PAYLOAD);
    for (int i = 0; i < 4; i++) buf[CH_TR_CRC + i] = (unsigned char)(crc >> (i * 8));
    const unsigned char* rec = buf;
    int recLen = CH_RECORD;
    if (!chunkStoredRaw(cx, cz)) {
        const int zlen = chunkCompress(buf, CH_RECORD);
        if (zlen > 0 && zlen < CH_RECORD) { rec = s_zbuf; recLen = zlen; }
    }
    if (!rf->writeChunk(cx & 31, cz & 31, rec, recLen)) return false;
    worldSlot(w, cx, cz)->unsaved = false;
    return true;
}
