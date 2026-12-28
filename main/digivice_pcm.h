// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "digivice.h"

// Only the Digivice worker writes PCM. The existing audio task owns
// the read cursor. All quantities here are mono samples at 32 kHz.
typedef struct { unsigned quiet,joins,restored; } DvPcm;

static void dv_pcm_write(DvPcm *p,Digivice *d,unsigned samples,bool enabled)
{
    tgz_audio_begin();
    // The mixer stops emitting at the end of a cue. When another cue
    // begins before that tail has drained, skipping the intervening
    // silence would splice the bursts and spend the playback reserve.
    // A drained queue already played the silence, so never pad it.
    bool pending=tgz_writer.free_slots<TGZ_PCM_SIZE;
    if(!enabled || !pending)p->quiet=0;
    if(p->quiet && dv_sound_active(d)) {
        unsigned room=tgz_writer.free_slots>samples?tgz_writer.free_slots-samples:0;
        unsigned count=p->quiet<room?p->quiet:room;
        // Reserve this slice's real samples first. No allocation or wait.
        if(count) {
            for(unsigned n=0;n<count;++n)tgz_sample(0);
            ++p->joins;
            p->restored+=count;
        }
        p->quiet=0;
    }
    unsigned start=tgz_writer.w;
    bool live=dv_audio(d,samples,enabled?tgz_sample:NULL) && enabled;
    unsigned sent=tgz_writer.w-start;
    if(!enabled || live || sent>=samples)p->quiet=0;
    else if(sent || pending) {
        p->quiet+=samples-sent;
        if(p->quiet>TGZ_MUSIC_LEAD)p->quiet=TGZ_MUSIC_LEAD;
    }
    tgz_audio_end(live);
}
