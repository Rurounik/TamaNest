/* Fixed stock layouts, checked against the ROM's own status displays.
 * Only operate on the named gauges. In particular the two clock counters
 * of Elfin Twins and the training/body data on Nikko are not happiness. */
typedef struct { uint8_t *food,*mood; unsigned max,hearts; } VpCare;

static bool vp_care(VpCare *p,bool fill)
{
    if (!s_spl || !s_ci || cls_is_mod(s_ci)) return false;
    SplState *s=&s_spl->s;
    uint8_t *r=s->ram;
    if (fill && (!s->stopped || s->keys || s->illegal || !(s->io[10]&4))) return false;
    switch (s_ci->kind) {
    case CLS_GYA: case CLS_CAT:
        if (r[0]!=3 || !r[5] || (r[16]&8)) return false;
        *p=(VpCare){r+31,r+30,8,4}; break;
    case CLS_AP2:
        if (r[9]!=16 || (fill && (r[2]!=0x16 || r[64] || r[65]))) return false;
        *p=(VpCare){r+60,r+62,4,4}; break;
    case CLS_AP8: case CLS_PRINCE: {
        uint8_t *food=s->data+(s_ci->kind==CLS_AP8 ? 0x47 : 0x52);
        if (!food[2] || (fill && r[0])) return false;
        *p=(VpCare){food,food-1,4,4}; break;
    }
    case CLS_TWINS:
        if (!r[13] || (fill && !(s->lcd[7]&1))) return false;
        *p=(VpCare){r+19,NULL,5,5}; break;
    default: return false;
    }
    if (*p->food>p->max || (p->mood && *p->mood>p->max)) return false;
    if (fill) {
        /* No writes in a selected menu. Side arrows and alert lamps remain live. */
        const VpGlass *g=vp_layout(s_ci->kind);
        for (unsigned i=0;i<g->count;i++) {
            unsigned b=g->lamp[i].bit;
            if (!(s->lcd[b>>3]&(1u<<(b&7)))) continue;
            if (g->lamp==vp_tw ? (i==1 || i==3 || i==6 || i>=10) : i<9) return false;
        }
        *p->food=p->max;
        if (p->mood) *p->mood=p->max;
    }
    return true;
}
static int vp_age(const SplState *snap)
{
    if (!snap || cls_is_mod(s_ci)) return -1;
    const uint8_t *r=snap->ram;
    int a;
    switch (s_ci->kind) {
    case CLS_GYA: case CLS_CAT:
        if (r[0]!=3 || (r[16]&8) || (r[12]&15)>9) return -1;
        a=(r[12]>>4)*10+(r[12]&15); break;
    case CLS_AP2:
        if (r[9]!=16 || r[56]>9 || r[57]>9) return -1;
        a=r[56]+10*r[57]; break;
    case CLS_AP8: case CLS_PRINCE: {
        unsigned base=s_ci->kind==CLS_AP8 ? 0x49 : 0x54;
        if (!snap->data[base]) return -1;
        a=snap->data[base+1]; break;
    }
    case CLS_TWINS: a=r[13]; break;
    default: return -1;
    }
    return a<=99 ? a : -1;
}
