/* Stock profiles only. The home clock and the alarm/age/elapsed counters
 * are separate. Never copy a wall-clock adjustment to the latter. */
static int vp_pair(const uint8_t *p)
{
    return p[0]<10 && p[1]<10 ? p[0]+p[1]*10 : 100;
}
static void vp_put(uint8_t *p,int v) { p[0]=v%10; p[1]=v/10; }
static int vp_bcd(unsigned n) { return (n&15)<10 ? (n>>4)*10+(n&15) : 100; }

static bool vp_clock_read(int *secs)
{
    if (cls_is_mod(s_ci)) return false;
    int h,m,s;
    const uint8_t *r=s_spl ? s_spl->s.ram : s_c->s.ram;
    switch (s_ci->kind) {
    case CLS_GYA: case CLS_CAT:
        if ((r[9]&15)>11 || ((r[9]&240)!=0 && (r[9]&240)!=240)) return false;
        h=(r[9]&15)+(r[9]&240 ? 12 : 0);
        m=vp_bcd(r[10]); s=vp_bcd(r[11]); break;
    case CLS_AP2:
        h=vp_pair(r+32);
        if (!h || h>12 || r[34]>1) return false;
        h=h%12+r[34]*12;
        m=vp_pair(r+30); s=vp_pair(r+28); break;
    case CLS_AP8: case CLS_PRINCE:
        h=r[20]; m=r[21]; s=r[22]/2; break;
    case CLS_TWINS:
        h=r[3]; m=r[4]; s=r[2]/2; break;
    case CLS_NIKKO:
        h=vp_pair(r+0x227); m=vp_pair(r+0x225); s=vp_pair(r+0x223); break;
    default: return false;
    }
    if (h>=24 || m>=60 || s>=60) return false;
    *secs=h*3600+m*60+s;
    return true;
}
static void vp_clock_write(int secs)
{
    int old;
    if (!vp_clock_read(&old)) return;
    int h=secs/3600, m=secs/60%60, s=secs%60;
    uint8_t *r=s_spl ? s_spl->s.ram : s_c->s.ram;
    switch (s_ci->kind) {
    case CLS_GYA: case CLS_CAT:
        r[9]=(h>=12 ? 240 : 0) | (h%12);
        r[10]=(m/10)*16+m%10; r[11]=(s/10)*16+s%10; break;
    case CLS_AP2:
        vp_put(r+28,s); vp_put(r+30,m); vp_put(r+32,h%12 ? h%12 : 12);
        r[34]=h>=12; break;
    case CLS_AP8: case CLS_PRINCE:
        r[20]=h; r[21]=m; r[22]=2*s+(r[22]&1); break;
    case CLS_TWINS:
        r[3]=h; r[4]=m; r[2]=2*s+(r[2]&1); break;
    case CLS_NIKKO:
        vp_put(r+0x223,s); vp_put(r+0x225,m); vp_put(r+0x227,h); break;
    }
}
