
#ifndef MCPSP_GPU_SPAWN_EGG_COLORS_H
#define MCPSP_GPU_SPAWN_EGG_COLORS_H

static inline unsigned int eggAbgr(unsigned int rgb) {
    unsigned int r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
    return 0xFF000000u | (b << 16) | (g << 8) | r;
}

static inline bool spawnEggColors(short data, unsigned int* base, unsigned int* spot) {
    unsigned int c1, c2;
    switch (data) {
        case 10: c1 = 0xa1a1a1; c2 = 0xff0000; break;
        case 11: c1 = 0x443626; c2 = 0xa1a1a1; break;
        case 12: c1 = 0xf0a5a2; c2 = 0xdb635f; break;
        case 13: c1 = 0xe7e7e7; c2 = 0xffb5b5; break;
        case 32: c1 = 0x00afaf; c2 = 0x799c65; break;
        case 33: c1 = 0x0da70b; c2 = 0x000000; break;
        case 34: c1 = 0xc1c1c1; c2 = 0x494949; break;
        case 35: c1 = 0x342d27; c2 = 0xa80e0e; break;
        case 36: c1 = 0xea9393; c2 = 0x4c7129; break;
        case 15: c1 = 0x563c33; c2 = 0xbd8b72; break;
        case 20: c1 = 0xd8d0c8; c2 = 0x6a8f3a; break;
        case 43: c1 = 0xf6b201; c2 = 0xfff87e; break;
        case 14: c1 = 0xd7d3d3; c2 = 0xceaf96; break;
        case 38: c1 = 0x161616; c2 = 0x000000; break;
        case 37: c1 = 0x51a03e; c2 = 0x7ebf6e; break;
        case 42: c1 = 0x340000; c2 = 0xfcfc00; break;
        case 48: c1 = 0x141414; c2 = 0x474d4d; break;
        case 44: c1 = 0x563c33; c2 = 0x799c65; break;
        case 45: c1 = 0x340000; c2 = 0x51a03e; break;
        case 39: c1 = 0x6e6e6e; c2 = 0x303030; break;
        case 22: c1 = 0xefde7d; c2 = 0x564434; break;
        case 75: c1 = 0xefc88e; c2 = 0x957256; break;
        case 21: c1 = 0xeefefe; c2 = 0xf28c1c; break;
        case 23: c1 = 0xc09e7d; c2 = 0xeee500; break;
        case 24: c1 = 0x534539; c2 = 0x867566; break;
        case 25: c1 = 0x1b0200; c2 = 0x51331d; break;
        case 17: c1 = 0x223b4d; c2 = 0x708899; break;
        case 112: c1 = 0xc1a76a; c2 = 0xe5c48b; break;
        case 109: c1 = 0xa00f10; c2 = 0x0e8474; break;
        case 108: c1 = 0xf6b201; c2 = 0x37c3f2; break;
        case 111: c1 = 0xef6915; c2 = 0xfff9ef; break;
        case 31: c1 = 0x223b4d; c2 = 0xf9f9f9; break;
        default: *base = *spot = 0xFFFFFFFFu; return false;
    }
    *base = eggAbgr(c1);
    *spot = eggAbgr(c2);
    return true;
}

static inline unsigned int eggMul(unsigned int a, unsigned int b) {
    unsigned int r = ((a & 0xFF) * (b & 0xFF)) / 255;
    unsigned int g = (((a >> 8) & 0xFF) * ((b >> 8) & 0xFF)) / 255;
    unsigned int bl = (((a >> 16) & 0xFF) * ((b >> 16) & 0xFF)) / 255;
    unsigned int al = (((a >> 24) & 0xFF) * ((b >> 24) & 0xFF)) / 255;
    return (al << 24) | (bl << 16) | (g << 8) | r;
}

#endif
