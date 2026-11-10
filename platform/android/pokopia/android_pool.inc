// Range-backed CPU-visible buffers for Android drivers without host imports.
// This shares the existing shadow synchronization/write-back and retirement
// machinery, but never allocates GPU storage for an entire guest memory pool.
typedef struct { const void *key; uint64_t lo,hi; } AndroidBufferRange;
static AndroidBufferRange *android_ranges;
static size_t android_nranges,android_cranges;
void vk_android_buffer_range(const void *key,uint64_t lo,uint64_t size) {
    plat_mutex_lock(&pool_lock);
    for(size_t i=0;i<android_nranges;i++)if(android_ranges[i].key==key){android_ranges[i]=(AndroidBufferRange){key,lo,lo+size};plat_mutex_unlock(&pool_lock);return 1;}
    if(android_nranges==android_cranges){size_t cap=android_cranges?android_cranges*2:128;void *p=realloc(android_ranges,cap*sizeof *android_ranges);if(!p)rt_fatal("Android buffer-range metadata allocation");android_ranges=p;android_cranges=cap;}
    android_ranges[android_nranges++]=(AndroidBufferRange){key,lo,lo+size};
    plat_mutex_unlock(&pool_lock);
}
void vk_android_buffer_forget(const void *key) {
    plat_mutex_lock(&pool_lock);
    for(size_t i=0;i<android_nranges;i++)if(android_ranges[i].key==key){android_ranges[i]=android_ranges[--android_nranges];break;}
    plat_mutex_unlock(&pool_lock);
}
static _Thread_local int android_retryable;
static _Thread_local const pool_t *android_grow_key;
static _Thread_local uint64_t android_grow_lo,android_grow_hi;
void vk_android_retryable(int on){android_retryable=on;}
int vk_android_migration_pending(void){return android_grow_key!=NULL;}
void vk_android_migrate(void) {
    // Called only after replay split+queue idle, with no guest draw/dispatch
    // issued by the interrupted preparation. Preserve GPU contents even when
    // its timeline writeback callback has not run yet.
    plat_mutex_lock(&pool_lock);
    PoolRec *parent=NULL;
    for(int i=0;i<pool_index.n;i++)if(pool_index.e[i].key==android_grow_key){parent=pool_index.e[i].buf;break;}
    if(!parent)rt_fatal("Android backing parent finalized during migration");
    uint64_t lo=android_grow_lo,hi=android_grow_hi;
    PoolRec *r=calloc(1,sizeof *r);if(!r)rt_fatal("Android migration metadata");
    r->key=(const pool_t*)r;r->kind=POOL_IMPORT;r->flags=parent->flags;r->lo=lo;r->size=hi-lo;
    if(!shadow_pool(vk_ctx(),r,lo,r->size))rt_fatal("Android grown backing allocation");
    unsigned count=0;
    for(PoolRec *old=parent->android_children;old;old=old->android_next) {
        if(old->android_retired || old->lo>=hi || old->lo+old->size<=lo)continue;
        if(old->lo<lo || old->lo+old->size>hi)rt_fatal("Android buddy migration is not nested");
        memcpy(r->smap+old->lo-r->import_lo,old->smap+old->lo-old->import_lo,old->size);
        pidx_remove(&pool_index,old->key,NULL);old->android_retired=1;count++;
        // Old Vulkan resources stay alive until parent finalization. Recorded
        // bindings and completion ownership cannot become dangling pointers.
    }
    r->android_next=parent->android_children;parent->android_children=r;parent->used=1;index_put(r);
    rt_log("Android buddy migration: %u backings into %#llx+%#llx; old buffers retained",count,(unsigned long long)lo,(unsigned long long)r->size);
    android_grow_key=NULL;
    plat_mutex_unlock(&pool_lock);
}
static int android_materialize(uint64_t addr,uint64_t size) {
    if(!size||addr+size<addr)return 1;
    plat_mutex_lock(&pool_lock);
    const pidx_ent *entry=pidx_find(&pool_index,addr,size);
    PoolRec *parent=entry?entry->buf:NULL;
    if(!parent||!parent->android_lazy){plat_mutex_unlock(&pool_lock);return 1;}
    uint64_t lo=addr,hi=addr+size;
    // When a real NVN buffer supplies the range, retain all its subviews in
    // one backing buffer. Very large heap-buffer containers are split by the
    // actual binding range instead (bounded by the device's descriptor limit).
    uint64_t limit=vk_ctx()->props.limits.maxStorageBufferRange;
    for(size_t i=0;i<android_nranges;i++) {
        const AndroidBufferRange *r=android_ranges+i;
        if(r->lo<=addr&&r->hi>=hi&&r->hi-r->lo<=limit&&r->lo>=parent->lo&&r->hi<=parent->lo+parent->size){lo=r->lo;hi=r->hi;break;}
    }
    rt_log("Android backing request: raw %#llx+%#llx selected %#llx+%#llx", (unsigned long long)addr,(unsigned long long)size,(unsigned long long)lo,(unsigned long long)(hi-lo));
    // Index only bytes owned by this buffer. shadow_pool aligns its backing
    // allocation internally; padding must not alias adjacent logical buffers.
    // For example [..53a100,..6ba100) and [..6ba100,..6ea100)
    // share an allocation page but do not share guest buffer bytes.
    // A buddy region is the smallest pool-relative power-of-two interval
    // containing the requested view. Adjacent overlapping views then resolve
    // to the same backing (e.g. the observed 4MiB+32 and 1MiB+32 views use8MiB).
    // No fixed guest address/size: derive it from the actual allocation span.
    uint64_t first=lo-parent->lo,last=hi-1-parent->lo,diff=first^last;
    uint64_t block=1;
    while(diff){block<<=1;diff>>=1;}
    if(block<0x1000)block=0x1000; // existing shadow allocation page granularity
    lo=parent->lo+(first&~(block-1));hi=lo+block;
    if(hi>parent->lo+parent->size)hi=parent->lo+parent->size;
    for(PoolRec *old=parent->android_children;old;old=old->android_next) {
        if(old->android_retired)continue;
        if(old->lo<=lo&&old->lo+old->size>=hi){plat_mutex_unlock(&pool_lock);return 1;}
        if(old->lo<hi&&old->lo+old->size>lo) {
            if(!android_retryable)rt_fatal("Android backing growth outside retryable draw/dispatch: %#llx+%#llx",(unsigned long long)lo,(unsigned long long)(hi-lo));
            if(!android_grow_key){android_grow_key=parent->key;android_grow_lo=lo;android_grow_hi=hi;}
            plat_mutex_unlock(&pool_lock);return 0;
        }
    }
    PoolRec *r=calloc(1,sizeof *r);if(!r)rt_fatal("Android range backing metadata");
    r->key=(const pool_t*)r;r->kind=POOL_IMPORT;r->flags=parent->flags;r->lo=lo;r->size=hi-lo;
    rt_log("Android buffer backing: guest %#llx+%#llx from pool %#llx+%#llx",(unsigned long long)lo,(unsigned long long)r->size,(unsigned long long)parent->lo,(unsigned long long)parent->size);
    if(!shadow_pool(vk_ctx(),r,lo,r->size))rt_fatal("Android range backing allocation failed");
    r->android_next=parent->android_children;parent->android_children=r;parent->used=1;
    index_put(r);
    plat_mutex_unlock(&pool_lock);
    return 1;
}
