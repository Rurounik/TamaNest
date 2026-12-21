/* Friends V8 local bridge, local-only integration for physical test.
 * Included by classic_6502.inc after cx_snapshot, before cx_emu_task.
 * CPU owns native state; UI owns selector + files. cl_mux publishes phase.
 */
#ifdef ESP_PLATFORM
#include "esp_system.h"
#endif
typedef enum {F8_IDLE,F8_SELECT,F8_COMMAND,F8_RUN,F8_SAVE,F8_ERROR} f8_phase;
struct f8_device {
    f8_phase phase;
    fv8_list roster,checkpoint_roster;
    fv8_id profile,recipient,checkpoint_profile;
    unsigned op;bool has_recipient,valid,abort,checkpoint_valid;
    bool ui_open,ui_armed,dirty,disk_ok,post_save_ok,native_presented;
    bool visit_settling,visit_quiet;
    uint64_t visit_quiet_since;
    fs_selector sel;
    fs_disk disk;
    fs_journal journal_work;
    fp_state peer_work;
    fv8_list live_work;
    fs_view view;
    uint8_t extra[24],extra_len,flags;
    uint32_t session_seed;
    fp_native_context native;
    fp_disk peer;
    fp_exchange exchange;
    bool peer_open,applied,has_receipt,married_native,input_blocked;
    uint8_t after_count,receipt[24];
    uint8_t inbox[5][34];
    bool inbox_ok;
};
static f8_phase f8_phase_get(cx_session *g){
    portENTER_CRITICAL(&cl_mux);f8_phase p=g->fv8->phase;portEXIT_CRITICAL(&cl_mux);return p;
}
static void f8_phase_set(cx_session *g,f8_phase p){
    portENTER_CRITICAL(&cl_mux);g->fv8->phase=p;portEXIT_CRITICAL(&cl_mux);
}
/* Only the CPU task calls this. Return true to suspend the guest. */
static bool f8_cpu_service(cx_session *g,uint64_t cycles){
    f8_device *d=g->fv8;f8_phase p=f8_phase_get(g);
    if(p==F8_IDLE&&vintage_tn_friends_local_gate_pending()){
        vintage_t7_set_buttons(0);
        d->op=0;d->has_recipient=false;
        d->valid=vintage_tn_friends_local_snapshot(&d->roster,&d->profile,&d->recipient,&d->op,&d->has_recipient);
        d->applied=d->peer_open=d->has_receipt=d->married_native=false;
        d->input_blocked=true;
        d->abort=false;d->native_presented=false;d->visit_settling=d->visit_quiet=false;
        d->inbox_ok=d->valid&&d->op==0x10&&vintage_tn_friends_local_inbox(d->inbox);
        memset(&d->exchange,0,sizeof d->exchange);
        if(d->valid){
            for(unsigned i=0;i<FP_ITEMS;i++)d->native.inventory[i]=vintage_t7_ram_read(fp_addr(i));
            d->native.month=vintage_t7_ram_read(0x304);d->native.day=vintage_t7_ram_read(0x305);
            d->native.hour=vintage_t7_ram_read(0x306);d->native.character=vintage_t7_ram_read(0x310);
            d->native.family=vintage_t7_ram_read(0x317);
            d->native.gift_category=vintage_t7_ram_read(0x2d8);d->native.gift_item=vintage_t7_ram_read(0x2d9);
        }
        ESP_LOGI(TAG,"[FV8_FIX06] gate op=%02x valid=%d CPU stack free=%u",d->op,(int)d->valid,(unsigned)uxTaskGetStackHighWaterMark(NULL));
        f8_phase_set(g,F8_SELECT);return true;
    }
    if(p==F8_SELECT||p==F8_SAVE||p==F8_ERROR)return true;
    if(p==F8_COMMAND){
        fv8_list *live=&d->live_work;fv8_id profile,recipient;unsigned op=0;bool has=false;
        bool ok=!d->abort&&vintage_tn_friends_local_snapshot(live,&profile,&recipient,&op,&has)&&
            fs_revalidate(&d->sel,live,&profile,has?&recipient:NULL,op)&&
            vintage_tn_friends_local_commit(op,&d->sel.candidate,d->flags,d->extra,d->extra_len);
        d->applied=ok;
        ESP_LOGI(TAG,"[FV8_FIX06] native commit op=%02x ok=%d abort=%d CPU stack free=%u",op,(int)ok,(int)d->abort,(unsigned)uxTaskGetStackHighWaterMark(NULL));
#ifdef ESP_PLATFORM
        if(d->op==0x10)ESP_LOGI(TAG,"[FRIENDS_TEXT_RX] %s",ok?"NATIVE_LINK_START":"NATIVE_LINK_REJECTED");
#endif
        if(!ok&&!vintage_tn_friends_local_cancel()){f8_phase_set(g,F8_ERROR);return true;}
        vintage_t7_set_buttons(0);f8_phase_set(g,F8_RUN);return false;
    }
    if(p==F8_RUN&&!vintage_tn_friends_local_inflight()&&!vintage_tn_friends_local_gate_pending()){
        uint8_t main=vintage_t7_ram_read(0x22),sub=vintage_t7_ram_read(0x24);
        /* Only checkpoint after the native social flow returns to a stable
         * home/menu. Do not save mid-RF or halfway through family animation. */
        bool canceled_editor=!d->applied&&((d->op==3&&main==8&&sub==5)||(d->op==0x11&&main==9&&sub==3));
        if((main==2&&sub==0)||(main==8&&sub==0)||(main==9&&sub==0)||canceled_editor){
            /* A visit returns to HOME before its final celebration audio
             * has necessarily drained. Keep the guest/audio/frame pump running;
             * only checkpoint after a continuous quiet guest-time interval.
             * No changes to ROM timing, sound synthesis or save transaction. */
            if(d->applied&&(d->op==4||d->op==5)){
                d->visit_settling=true;
                uint8_t level=0;
                if(vintage_t7_snd_tone_hz(&level)){d->visit_quiet=false;return false;}
                if(!d->visit_quiet){d->visit_quiet=true;d->visit_quiet_since=cycles;return false;}
                if(cycles-d->visit_quiet_since<3200000ULL)return false;
                d->visit_settling=false;
            }
            vintage_t7_set_buttons(0);
            d->checkpoint_valid=vintage_tn_friends_local_roster(&d->checkpoint_roster,&d->checkpoint_profile);
            /* An invalid roster can reject the selector before any exchange.
             * After the native cancel, close the overlay without authorizing
             * a save or turning a declined connection into a fatal write error. */
            if(!d->applied&&!d->checkpoint_valid){
                f8_phase_set(g,F8_SAVE);return true;
            }
            if(d->applied){
                if(d->exchange.op)d->after_count=vintage_t7_ram_read(fp_addr(d->exchange.item));
                if(d->op==0x11)d->has_receipt=vintage_tn_friends_local_text_receipt(d->receipt);
                if(d->op==0x10){
                    /* Only the ROM can insert the received letter. Inspect
                     * its actual newest record, not just RF or OK animation. */
                    bool ok=vintage_tn_friends_local_inbox(d->inbox);
                    const fv8_id *sender=&d->sel.candidate.identity;
                    bool confirmed=ok&&(d->inbox[0][0]&63)==sender->id[0]&&
                        (d->inbox[0][1]&63)==sender->id[1]&&
                        !memcmp(d->inbox[0]+2,sender->name,8)&&!memcmp(d->inbox[0]+10,d->extra,24);
#ifdef ESP_PLATFORM
                    ESP_LOGI(TAG,"[FRIENDS_TEXT_RX] %s sender=%02x:%02x",confirmed?"NATIVE_INBOX_OK":"NATIVE_INBOX_NOT_CONFIRMED",(unsigned)sender->id[0],(unsigned)sender->id[1]);
#else
                    (void)confirmed;
#endif
                }
                if(d->op==4||d->op==5){
                    uint8_t family=vintage_t7_ram_read(0x317);
                    d->married_native=vintage_tn_friends_local_marriage_negotiated()&&
                        d->native.family==255&&(family==1||family==2);
                }
            }
            ESP_LOGI(TAG,"[FV8_FIX08] CPU native snapshot begin stack=%u",(unsigned)uxTaskGetStackHighWaterMark(NULL));
            if(!cx_snapshot(g)){f8_phase_set(g,F8_ERROR);return true;}
            ESP_LOGI(TAG,"[FV8_FIX08] CPU native snapshot end");
            portENTER_CRITICAL(&cl_mux);g->request=false;g->ready=false;d->phase=F8_SAVE;portEXIT_CRITICAL(&cl_mux);
            return true;
        }else if(d->visit_settling){d->visit_quiet=false;}
    }
    return false;
}
static bool f8_render(const fs_view *v){
    int rows=(STRIP_BYTES/(480*2))&~1;if(rows<2)return false;
    pm_hold(s_pm_disp,true);bool ok=true;
    for(int y=0;y<480&&ok;y+=rows){
        int end=y+rows<480?y+rows:480;uint16_t *o=s_strip;
        for(int yy=y;yy<end;yy+=2){
            uint16_t *line=o;
            for(int x=0;x<240;x++){
                unsigned value=fs_pixel(v,x,yy/2);
                uint16_t color=cl_pal_pick(value,cl_pal_t7_original[value]);
                *o++=color;*o++=color;
            }
            memcpy(o,line,480*2);o+=480;
        }
        ok=esp_lv_adapter_dummy_draw_blit(s_disp,0,y,480,end,s_strip,true)==ESP_OK;
    }
    pm_hold(s_pm_disp,false);return ok;
}
/* Local virtual counterpart only. All rewards and guest mutations are
 * executed by the original ROM. Finite partner state is transactional. */
static bool f8_payload(f8_device *d){
    d->extra_len=0;d->flags=0;d->peer_open=false;
    if(d->op==0x30)return true;
    ESP_LOGI(TAG,"[FV8_FIX08] peer open op=%02x",d->op);
    if(!fp_disk_open(&d->peer,CL_BASE "saves",&d->profile,&d->sel.candidate.identity)){
        /* The native letter does not depend on the optional virtual peer
         * mailbox. Never overwrite an invalid peer file. */
        if(d->op==0x10){d->extra_len=24;fp_text_payload(esp_random(),d->inbox_ok?d->inbox:NULL,d->extra);return true;}
        if(d->op==0x11){ESP_LOGW(TAG,"[FV8_FIX08] peer mailbox unavailable; native Text only");return true;}
        return false;
    }
    ESP_LOGI(TAG,"[FV8_FIX08] peer open OK slot=%d",d->peer.slot);
    if(d->sel.new_peer&&d->peer.slot!=-1)return false; /* never resurrect an old identity */
    d->peer_open=true;
    int i=fv8_find(&d->roster,&d->sel.candidate.identity);
    unsigned bar=i>=0?d->roster.row[i].interaction:0;
    bool eligible=fp_compatible(&d->native,&d->sel.candidate,&d->peer.state,bar);
    uint32_t seed=esp_random();
    switch(d->op){
    case 2:
        d->extra_len=2;
        return fp_plan_receive(&d->peer.state,d->native.inventory,seed,&d->exchange,d->extra);
    case 3:
        return fp_plan_give(&d->peer.state,d->native.inventory,d->native.gift_category,
                            d->native.gift_item,&d->exchange);
    case 4:
        d->flags=eligible&&bar>=20?0x10:0;d->extra_len=1;d->extra[0]=eligible;return true;
    case 5:
        d->flags=eligible&&bar>=20?0x10:0;d->extra_len=3;
        fp_visit_payload(&d->native,eligible,bar,seed,d->extra);return true;
    case 0x10:
        d->extra_len=24;fp_text_payload(seed,d->inbox_ok?d->inbox:NULL,d->extra);return true;
    case 6:case 7:case 0x11:return true;
    default:return false;
    }
}
static void f8_error_view(f8_device *d,const char *title){
    memset(&d->view,0,sizeof d->view);
    snprintf(d->view.title,sizeof d->view.title,"%s",title);
    strcpy(d->view.row[0],"CANCEL");d->view.rows=1;d->dirty=true;
    d->abort=true;
    ESP_LOGW(TAG,"[FV8_FIX06] selector error: %s UI stack free=%u",title,(unsigned)uxTaskGetStackHighWaterMark(NULL));
}
/* FIX07: native Text already owns the recipient choice. Never open a
 * second selector or redirect an addressed letter to another identity. */
static bool f8_auto_letter(fs_selector *s,uint32_t seed){
    if(s->op==0x10)return fs_random_sender(s,seed);
    if(s->op!=0x11||!s->has_recipient||s->known_count!=1)return false;
    fs_known(s);
    return fs_choose(s,0)&&s->state==FS_CHECK&&
        fv8_equal(&s->recipient,&s->candidate.identity);
}
/* UI owns this function and metadata. No direct guest reads/writes. */
static bool f8_ui_service(cx_session *g,uint8_t keys,bool *save_pending,bool *save_error,
                          int64_t *last_save){
    f8_device *d=g->fv8;f8_phase p=f8_phase_get(g);
    if(p==F8_SAVE){
        if(!d->applied&&!d->checkpoint_valid){
            d->ui_open=d->ui_armed=false;d->post_save_ok=false;
            f8_phase_set(g,F8_IDLE);return false;
        }
        ESP_LOGI(TAG,"[FV8_FIX06] checkpoint begin UI stack free=%u",(unsigned)uxTaskGetStackHighWaterMark(NULL));
        /* Prepare a peer-side change only after the native outcome is observed.
         * Bind it to the exact next guest checkpoint before writing the save. */
        bool ok=d->checkpoint_valid;
        bool staged=false;
        if(ok&&d->applied&&d->peer_open&&fv8_find(&d->checkpoint_roster,&d->peer.state.peer)>=0){
            fp_state *next=&d->peer_work;*next=d->peer.state;bool changed=false;
            if(d->exchange.op){
                changed=fp_commit_exchange(next,&d->exchange,d->after_count);
                if(!changed&&d->after_count!=d->exchange.before)ok=false;
            }
            else if(d->has_receipt)changed=fp_receive_message(next,d->receipt,next->seq);
            else if(d->married_native)changed=fp_marriage_complete(next,next->seq,true);
            if(ok&&changed){
                ok=g->seq!=UINT32_MAX&&fp_stage(CL_BASE "saves",next,g->seq+1,cl_crc32(g->state,g->state_size));
                staged=ok;
            }
        }
#ifdef ESP_PLATFORM
        int64_t write_start=esp_timer_get_time();
#endif
        ESP_LOGI(TAG,"[FV8_FIX08] native checkpoint write begin seq=%lu",(unsigned long)g->seq);
        if(ok)ok=cx_write(g);
        ESP_LOGI(TAG,"[FV8_FIX08] native checkpoint write end ok=%d",(int)ok);
        if(ok&&staged)ok=fp_recover(CL_BASE "saves",&d->checkpoint_profile,g->seq,cl_crc32(g->state,g->state_size));
        if(ok&&d->disk_ok&&d->checkpoint_valid&&
           fv8_equal(&d->checkpoint_profile,&d->disk.journal.meta.profile)){
            fs_journal *next=&d->journal_work;
            ok=fs_journal_reconcile(next,&d->disk.journal,&d->checkpoint_roster)&&
                fs_disk_commit(&d->disk,CL_BASE "saves",next);
        }
#ifdef ESP_PLATFORM
        if(d->op==4||d->op==5)ESP_LOGI(TAG,"[FRIENDS_VISIT_SAVE] settled=%d write_us=%lld ok=%d",(int)d->visit_quiet,(long long)(esp_timer_get_time()-write_start),(int)ok);
#endif
        *save_error=!ok;*save_pending=false;*last_save=esp_timer_get_time();
        d->ui_open=false;d->ui_armed=false;d->post_save_ok=ok;
        ESP_LOGI(TAG,"[FV8_FIX06] checkpoint end op=%02x ok=%d UI stack free=%u",d->op,(int)ok,(unsigned)uxTaskGetStackHighWaterMark(NULL));
        f8_phase_set(g,ok?F8_IDLE:F8_ERROR);return false;
    }
    if(p==F8_ERROR){
        /* No silent resume from an impossible guest state. Caller exits
         * preserving last verified checkpoint. */
        *save_error=true;return true;
    }
    if(p!=F8_SELECT){d->ui_open=false;return p==F8_COMMAND;}
    if(!d->ui_open){
        d->ui_open=true;d->ui_armed=false;d->dirty=true;d->abort=false;
        d->disk_ok=d->valid&&fs_disk_open(&d->disk,CL_BASE "saves",&d->profile);
        if(d->disk_ok){
            fs_journal *next=&d->journal_work;
            d->disk_ok=fs_journal_reconcile(next,&d->disk.journal,&d->roster);
            if(d->disk_ok&&next->sequence!=d->disk.journal.sequence)
                d->disk_ok=fs_disk_commit(&d->disk,CL_BASE "saves",next);
        }
        if(fs_text(d->op)){
            /* No overlay, extra click or touch for either Text direction.
             * Native RF still performs the exchange and writes the inbox. */
            d->dirty=false;
            /* A native Text operation must not require an auxiliary file
             * to exist or be writable. Use a temporary empty index if needed. */
            fv8_meta *meta=&d->journal_work.meta;
            if(d->disk_ok)*meta=d->disk.journal.meta;
            else{memset(meta,0,sizeof *meta);meta->profile=d->profile;}
            bool ok=d->valid&&fs_begin(&d->sel,&d->roster,meta,&d->profile,
                     d->has_recipient?&d->recipient:NULL,d->op,esp_random())&&
                     f8_auto_letter(&d->sel,esp_random())&&f8_payload(d);
            d->abort=!ok;
            if(ok)d->session_seed=esp_random();
            ESP_LOGI(TAG,"[FRIENDS_AUTO_TEXT] op=%02x %s",d->op,ok?"NATIVE_LINK":"NATIVE_CANCEL");
            f8_phase_set(g,F8_COMMAND);return true;
        }
        if(!d->disk_ok||
           !fs_begin(&d->sel,&d->roster,&d->disk.journal.meta,&d->profile,
                     d->has_recipient?&d->recipient:NULL,d->op,esp_random())){
            f8_error_view(d,"SAVE CHECK");
        }else fs_view_make(&d->sel,&d->view);
    }
    int x=0,y=0;bool touch=bsp_vintage_touch_point(&x,&y);
    if(touch)cl_touch_orient(s_flip,&x,&y);
    if(!keys&&!touch)d->ui_armed=true;
    if(d->ui_armed&&(keys||touch)){
        d->ui_armed=false;
        if(d->abort){f8_phase_set(g,F8_COMMAND);return true;}
        bool changed=keys?fs_keys(&d->sel,keys):fs_touch(&d->sel,x,y);
        if(changed){
            if(d->sel.state==FS_ABORT){d->abort=true;f8_phase_set(g,F8_COMMAND);return true;}
            if(d->sel.state==FS_CHECK){
                ESP_LOGI(TAG,"[FV8_FIX06] selected op=%02x new=%d UI stack free=%u",d->op,(int)d->sel.new_peer,(unsigned)uxTaskGetStackHighWaterMark(NULL));
                if(!f8_payload(d)){f8_error_view(d,d->op==2||d->op==3?"NO GIFT":"SAVE CHECK");}
                else{
                    bool ok=true;
                    if(d->sel.new_peer){
                        fs_journal *next=&d->journal_work;
                        ESP_LOGI(TAG,"[FV8_FIX08] journal prepare begin");
                        ok=fs_journal_prepare(next,&d->disk.journal,&d->roster,&d->sel.candidate);
                        ESP_LOGI(TAG,"[FV8_FIX08] journal prepare end ok=%d; commit begin",(int)ok);
                        if(ok)ok=fs_disk_commit(&d->disk,CL_BASE "saves",next);
                        ESP_LOGI(TAG,"[FV8_FIX08] journal commit end ok=%d",(int)ok);
                    }
                    if(ok){ESP_LOGI(TAG,"[FV8_FIX06] selection ready UI stack free=%u",(unsigned)uxTaskGetStackHighWaterMark(NULL));d->session_seed=esp_random();f8_phase_set(g,F8_COMMAND);return true;}
                    f8_error_view(d,"SAVE CHECK");
                }
            }else{fs_view_make(&d->sel,&d->view);d->dirty=true;}
        }
    }
    if(d->dirty&&f8_render(&d->view))d->dirty=false;
    return true;
}
