/* SPDX-License-Identifier: GPL-3.0-or-later
 * The UI can compose the next frame while the paused DMC worker sends
 * the previous one. Only the UI touches guest data. */
_Static_assert(DB_W%DB_BLOCK==0 && DB_W/DB_BLOCK<32,"Bank damage mask");
#if CONFIG_TAMANEST_BOARD_LCD154
_Static_assert(DB_W==BSP_LCD_PHYS_H_RES && DB_W==BSP_LCD_PHYS_V_RES,"Bank LCD geometry");
_Static_assert(sizeof(DbLcdPlan)<=STRIP_BYTES,"Bank LCD scratch space");
#else
/* The AMOLED needs four RGB565 pixels per logical pixel. Keep both
 * coordinates even and split tall regions at the DMA buffer capacity. */
enum { DB_AMOLED_PIXELS=STRIP_BYTES/(4*sizeof(uint16_t)) };
_Static_assert(DB_AMOLED_PIXELS>=6u*DB_W,"Bank AMOLED strip budget");
static bool db_amoled_single;
static bool db_amoled_send(const uint16_t *frame,const DbLcdRect *areas,unsigned count)
{
    /* dc_extra belongs to the paused session. Its lifetime covers db_run.
     * Fall back to blocking transfers if the second strip is unavailable. */
    const bool dual=dc_extra && !db_amoled_single;
    bool flip=false,ok=true;
    for(unsigned i=0;i<count && ok;i++){
        const DbLcdRect a=areas[i];
        int w=a.x1-a.x0,rows=DB_AMOLED_PIXELS/w;
        for(int y=a.y0;y<a.y1;y+=rows){
            int h=a.y1-y<rows?a.y1-y:rows;
            uint16_t *buf=flip?dc_extra:s_strip;
            DbWord *dst=(DbWord *)(void *)buf;
            for(int j=0;j<h;j++,dst+=2*w){
                const uint16_t *src=frame+(y+j)*DB_W+a.x0;
                for(int x=0;x<w;x++){
                    uint32_t pair=(uint32_t)__builtin_bswap16(src[x])*0x10001u;
                    dst[x]=dst[w+x]=pair;
                }
            }
            if(esp_lv_adapter_dummy_draw_blit(s_disp,2*a.x0,2*y,2*a.x1,2*(y+h),buf,!dual)!=ESP_OK){
                ok=false;
                break;
            }
            if(dual)flip=!flip;
        }
    }
    /* Same QSPI fence as dc_send, including after a rejected strip.
     * The next complete redraw uses a single buffer on any error. */
    if(dual && panel_cmd(0x00)!=ESP_OK)ok=false;
    if(!ok)db_amoled_single=true;
    return ok;
}
#endif

/* One in-flight batch. Publish both pointers with the count. The worker
 * releases them only after DMA has drained, including on a failed strip. */
static const uint16_t *db_lcd_pixels;
static const DbLcdRect *db_lcd_areas;
static int db_lcd_count;
static int db_lcd_state(void){return __atomic_load_n(&db_lcd_count,__ATOMIC_ACQUIRE);}
static void db_lcd_send(void)
{
    int n=db_lcd_state();
    if(n<=0)return;
#if CONFIG_TAMANEST_BOARD_LCD154
    bool ok=bsp_lcd_present_native(db_lcd_pixels,db_lcd_areas,(unsigned)n);
#else
    bool ok=db_amoled_send(db_lcd_pixels,db_lcd_areas,(unsigned)n);
#endif
    __atomic_store_n(&db_lcd_count,ok?0:-1,__ATOMIC_RELEASE);
}
static bool db_lcd_finish(void)
{
    int state;
    while((state=db_lcd_state())>0)vTaskDelay(1);
    if(state<0)__atomic_store_n(&db_lcd_count,0,__ATOMIC_RELEASE);
    return state==0;
}

/* Find changed groups of eight pixels. Both images start on word boundaries.
 * A bit for each group keeps distant sprites in separate SPI windows. */
static uint32_t db_lcd_row(const uint16_t *src,const uint16_t *prev)
{
    if(!memcmp(src,prev,DB_W*sizeof *src))return 0;
    const DbWord *a=(const DbWord *)(const void *)src,*b=(const DbWord *)(const void *)prev;
    uint32_t mask=0;
    for(int i=0;i<DB_W/DB_BLOCK;i++,a+=4,b+=4){
        if((a[0]^b[0])|(a[1]^b[1])|(a[2]^b[2])|(a[3]^b[3]))mask|=1u<<i;
    }
    return mask;
}

/* Trim the two outer blocks at DMA word granularity. At least one pair
 * in each outer block differs on some row of the selected window. */
static void db_lcd_trim(DbLcdRect *a,const uint16_t *frame,const uint16_t *prev)
{
    const DbWord *p=(const DbWord *)(const void *)frame,*q=(const DbWord *)(const void *)prev;
    int left=a->x0/2,right=a->x1/2;
    int l=left+DB_BLOCK/2-1,r=right-DB_BLOCK/2+1;
    for(int y=a->y0;y<a->y1 && (l>left || r<right);y++){
        int offset=y*(DB_W/2);
        for(int i=left;i<l;i++)if(p[offset+i]!=q[offset+i]){l=i;break;}
        for(int i=right;i>r;i--)if(p[offset+i-1]!=q[offset+i-1]){r=i;break;}
    }
    a->x0=2*l;a->x1=2*r;
}

/* Only merge regions if the result fits one DMA strip. The AMOLED
 * can also combine nearby fragments within a line of scrolling text. */
static bool db_lcd_join(DbLcdRect *a,unsigned n,int l,int r,int y,int h)
{
    while(n){
        DbLcdRect *b=a+--n;
        int bottom=y+h;
#if CONFIG_TAMANEST_BOARD_LCD154
        if(b->y1>y || b->y1+2<y || b->x1<=l || b->x0>=r)continue;
#else
        if(b->y1+8<y)continue;
        if(b->y1>bottom)bottom=b->y1;
#endif
        int left=b->x0<l?b->x0:l,right=b->x1>r?b->x1:r;
        int area=(right-left)*(bottom-b->y0);
        int extra=area-(r-l)*h-(b->x1-b->x0)*(b->y1-b->y0);
#if CONFIG_TAMANEST_BOARD_LCD154
        if(area>DB_W*DB_BAND || extra>64)continue;
#else
        if(area>DB_AMOLED_PIXELS || extra>DB_WINDOW_COST)continue;
#endif
        b->x0=left;b->x1=right;b->y1=bottom;
        return true;
    }
    return false;
}

/* Cost is in pixels. A command has a fixed setup cost, so bridge small
 * gaps, but only while the extra area fits that budget. */
static unsigned db_lcd_windows(uint32_t mask,int y,int h,DbLcdRect *areas,unsigned *count)
{
    unsigned cost=0;
    while(mask){
        int first=__builtin_ctz(mask),end=first;
        do{
            int x=__builtin_ctz(mask);
            if((x-end)*DB_BLOCK*h>DB_WINDOW_COST)break;
            end=x+__builtin_ctz(~(mask>>x));
            mask&=~((1u<<end)-1u);
        }while(mask);
        int l=first*DB_BLOCK,r=end*DB_BLOCK;
        cost+=DB_WINDOW_COST+(r-l)*h;
#if !CONFIG_TAMANEST_BOARD_LCD154
        /* At 2x a wide band may need two physical writes. */
        if((r-l)*h>DB_AMOLED_PIXELS)cost+=DB_WINDOW_COST;
#endif
        if(!areas || db_lcd_join(areas,*count,l,r,y,h))continue;
        if(*count==DB_AREAS)return 0;
        areas[(*count)++]=(DbLcdRect){l,y,r,y+h};
    }
    return cost;
}

/* Choose the height of each band to fit the artwork. A fixed height
 * repeatedly transmits wide blank rows while scrolling the version list.
 * Bound the search to one full-width DMA strip. */
static unsigned db_lcd_changes(DbLcdPlan *plan,DbLcdRect *areas,
                               const uint16_t *frame,const uint16_t *prev)
{
    plan->cost[DB_W]=0;
    for(int y=DB_W-1;y>=0;y--){
        plan->mask[y]=db_lcd_row(frame+y*DB_W,prev+y*DB_W);
        plan->rows[y]=1;
        if(!plan->mask[y]){plan->cost[y]=plan->cost[y+1];continue;}
        uint32_t mask=0;
        plan->cost[y]=UINT32_MAX;
        for(int h=1;h<=DB_BAND && y+h<=DB_W;h++){
            mask|=plan->mask[y+h-1];
            if(!plan->mask[y+h-1])continue;
            unsigned cost=plan->cost[y+h]+db_lcd_windows(mask,y,h,NULL,NULL);
            if(cost<plan->cost[y]){plan->cost[y]=cost;plan->rows[y]=h;}
        }
    }
    unsigned n=0;
    for(int y=0;y<DB_W;y+=plan->rows[y]){
        if(!plan->mask[y])continue;
        int h=plan->rows[y];
        uint32_t mask=0;
        for(int j=0;j<h;j++)mask|=plan->mask[y+j];
        if(!db_lcd_windows(mask,y,h,areas,&n)){
            areas[0]=(DbLcdRect){0,0,DB_W,DB_W};
            return 1;
        }
    }
    for(unsigned i=0;i<n;i++)db_lcd_trim(areas+i,frame,prev);
    return n;
}

static void db_present(DbUi *v,unsigned now)
{
    /* The LCD BSP has dedicated transfer buffers. The AMOLED needs
     * s_strip for pixel data until the last blit has completed. */
#if CONFIG_TAMANEST_BOARD_LCD154
    DbLcdPlan *plan=(DbLcdPlan *)(void *)s_strip;
#else
    DbLcdPlan *plan=&v->canvas->plan;
#endif
    const uint16_t *prev=v->screen;
    bool flip=prev==v->canvas->screen;
    v->screen=flip?v->canvas->sent:v->canvas->screen;
    DbLcdRect *areas=plan->areas[flip];
    db_draw(v,now);
    unsigned n=v->painted?db_lcd_changes(plan,areas,v->screen,prev):0;
    if(!db_lcd_finish() || !v->painted){
        areas[0]=(DbLcdRect){0,0,DB_W,DB_W};
        n=1;
    }
    v->painted=true;
    if(!n)return;
    db_lcd_pixels=v->screen;
    db_lcd_areas=areas;
    __atomic_store_n(&db_lcd_count,(int)n,__ATOMIC_RELEASE);
}

static void db_lcd_wait(unsigned started)
{
    /* 16 + 17 + 17 ms per three frames. Count input, rendering and any
     * backpressure against the budget. Yield even after a slow frame. */
    static unsigned phase;
    unsigned budget=phase?17:16;
    phase=(phase+1)%3;
    unsigned elapsed=db_ms()-started;
    unsigned ticks=elapsed<budget?pdMS_TO_TICKS(budget-elapsed):0;
    vTaskDelay(ticks?ticks:1);
}
