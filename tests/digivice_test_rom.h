// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstdio>

// Reuse the launcher's 64 KiB identity for each user-supplied program.
// dv_open checks this value again, the cartridge size and the variant.
static uint32_t test_fingerprint(const char *name) {
    FILE *in=fopen(name,"rb");
    if(!in)return 0;
    uint32_t result=2166136261u;
    unsigned char buf[1024];
    for(unsigned n=0;n<64;++n) {
        if(fread(buf,1,sizeof buf,in)!=sizeof buf) {result=0;break;}
        for(auto b:buf)result=(result^b)*16777619u;
    }
    fclose(in);
    return result;
}
