"""Apply explicit Vulkan1.1 adaptations to the isolated Android runtime."""
from pathlib import Path
import shutil

def apply(runtime, tracked):
 def edit(name,old,new):
  p=runtime/name;s=p.read_text()
  if old not in s:raise RuntimeError('Mali adaptation needs review: '+name+' '+old[:70])
  p.write_text(s.replace(old,new))
 for name in ['legacy_device.c','legacy_sync.c','legacy_vk.h','legacy_render.c','legacy_render.h']:
  shutil.copy2(tracked/name,runtime/name)
 edit('vk.h','#include "vk_rec.h"','#include "legacy_vk.h"\n#include "legacy_render.h"\n#include "vk_rec.h"')
 edit('vk_device.c','if (p.apiVersion < VK_API_VERSION_1_3)','if (p.apiVersion < VK_API_VERSION_1_1)')
 edit('vk_device.c','    VK_KHR_SWAPCHAIN_EXTENSION_NAME, VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME, VK_EXT_DEPTH_CLIP_CONTROL_EXTENSION_NAME,\n    VK_EXT_EXTERNAL_MEMORY_HOST_EXTENSION_NAME','    VK_KHR_SWAPCHAIN_EXTENSION_NAME')
 edit('vk_device.c','static int create_device(void) {','static int create_device(void) {\n    extern int pokopia_create_legacy_device(VkCtx *);\n    return pokopia_create_legacy_device(&g_vk);\n#if 0')
 edit('vk_device.c','static long g_errors_total;','#endif\nstatic long g_errors_total;')
 # The excluded original function's closing brace belongs outside the #if.
 edit('vk_device.c','    return 1;\n}\n\n#endif\nstatic long g_errors_total;','    return 1;\n#endif\n}\n\nstatic long g_errors_total;')
 # Android's pipeline functions use the existing allocated-set path when push descriptors are absent.
 edit('vk_pipeline.c','    P.max_push = pd.maxPushDescriptors;','    P.max_push = 0; // Vulkan1.1 allocated descriptor sets, no push-descriptor extension')
 edit('vk_pipeline.c','    for (size_t i = 0; i < sizeof core / sizeof *core; i++) P.dyn[P.n_dyn++] = core[i];','''    const VkDynamicState legacy[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR,VK_DYNAMIC_STATE_DEPTH_BIAS,
        VK_DYNAMIC_STATE_BLEND_CONSTANTS,VK_DYNAMIC_STATE_STENCIL_COMPARE_MASK,VK_DYNAMIC_STATE_STENCIL_WRITE_MASK,VK_DYNAMIC_STATE_STENCIL_REFERENCE};
    for(unsigned i=0;i<sizeof legacy/sizeof *legacy;i++)P.dyn[P.n_dyn++]=legacy[i];''')
 edit('vk_pipeline.c','    P.dyn[P.n_dyn++] = P.dyn_vi ? VK_DYNAMIC_STATE_VERTEX_INPUT_EXT : VK_DYNAMIC_STATE_VERTEX_INPUT_BINDING_STRIDE;','    // Vertex formats and strides are baked into the classic pipeline.')
 edit('vk_pipeline.c','    uint8_t pad2[2];\n} GKey;','''    uint8_t pad2[2];
    ds_st legacy_ds; poly_st legacy_poly;
    uint32_t legacy_stride[17];
    uint8_t legacy_topology, legacy_discard, legacy_restart;
} GKey;''')
 edit('vk_pipeline.c','    k->vs = s->vs, k->fs = s->fs;','''    k->legacy_ds=s->ds; k->legacy_poly=s->poly;
    k->legacy_topology=(uint8_t)vk_pipeline_topology(s->prim); k->legacy_discard=s->raster_discard; k->legacy_restart=s->prim_restart;
    k->vs = s->vs, k->fs = s->fs;''')
 edit('vk_pipeline.c','        for (uint32_t i = 0; i < v.n_bind; i++)\n            k->rate[v.b[i].binding] = v.b[i].inputRate == VK_VERTEX_INPUT_RATE_INSTANCE ? 2 : 1;','''        for (uint32_t i = 0; i < v.n_bind; i++) {
            k->rate[v.b[i].binding] = v.b[i].inputRate == VK_VERTEX_INPUT_RATE_INSTANCE ? 2 : 1;
            k->legacy_stride[v.b[i].binding]=v.b[i].stride;
        }''')
 edit('vk_pipeline.c','.topology = class_base[k->topo_class]};','.topology = (VkPrimitiveTopology)k->legacy_topology, .primitiveRestartEnable=k->legacy_restart};')
 edit('vk_pipeline.c','VkPipelineViewportStateCreateInfo vp = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .pNext = &clip};','''VkPipelineViewportStateCreateInfo vp = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount=1,.scissorCount=1};
    if(k->minus_w)rt_fatal("Android: negative-one-to-one depth requires shader conversion");''')
 edit('vk_pipeline.c','    VkPipelineColorBlendAttachmentState cba[8];','''    rs.cullMode=(VkCullModeFlags)(k->legacy_poly.cull&3);
    rs.frontFace=k->legacy_poly.front==NVN_FRONT_FACE_CW?VK_FRONT_FACE_CLOCKWISE:VK_FRONT_FACE_COUNTER_CLOCKWISE;
    unsigned pm=k->legacy_poly.mode<=NVN_POLYGON_MODE_FILL?k->legacy_poly.mode:NVN_POLYGON_MODE_FILL;
    rs.depthBiasEnable=(k->legacy_poly.offset_en>>pm)&1;rs.rasterizerDiscardEnable=k->legacy_discard;
    ds.depthTestEnable=k->legacy_ds.dt;ds.depthWriteEnable=k->legacy_ds.dw;ds.depthCompareOp=compare_op(k->legacy_ds.df);ds.stencilTestEnable=k->legacy_ds.st;
    ds.front=(VkStencilOpState){stencil_op(k->legacy_ds.fail_f),stencil_op(k->legacy_ds.zpass_f),stencil_op(k->legacy_ds.zfail_f),compare_op(k->legacy_ds.sf_f),0,0,0};
    ds.back=(VkStencilOpState){stencil_op(k->legacy_ds.fail_b),stencil_op(k->legacy_ds.zpass_b),stencil_op(k->legacy_ds.zfail_b),compare_op(k->legacy_ds.sf_b),0,0,0};
    VkPipelineColorBlendAttachmentState cba[8];''')
 edit('vk_pipeline.c','    if (k->fbl & 1) pi.flags','''    pi.pNext=NULL;
    pi.renderPass=vk_rp_compat(k->n_color,(const VkFormat*)k->color,(VkFormat)k->depth,(VkFormat)k->stencil,(VkSampleCountFlagBits)k->samples);
    if(!pi.renderPass)goto out;
    if (k->fbl & 1) pi.flags''')
 edit('vk_pipeline.c','void vk_pipeline_set_dynamic(VkCommandBuffer cb, const VkPipeState *s) {','''void vk_pipeline_set_dynamic(VkCommandBuffer cb, const VkPipeState *s) {
    // These states are now part of GKey and VkGraphicsPipelineCreateInfo.
    (void)cb;(void)s;return;''')
 edit('vk_exec.c','    vkCmdBeginRendering(ex->cb, &ri);','    vk_begin_rendering(ex->cb,&ri,ex->pass_color,ex->depth.format,(VkSampleCountFlagBits)ex->pass_samples);')
 edit('vk_exec.c','    vkCmdEndRendering(ex->cb);','    vk_end_rendering(ex->cb);')
 # Texture quality is now shared: TOTK_LOW_END / TOTK_MIP_BIAS / TOTK_ANISO
 # in source/runtime/vk_texture.c, so Android and desktop use one path.
 edit('vk_exec_draw.c','vkCmdSetViewportWithCount(cb, 1, &v);','vkCmdSetViewport(cb, 0, 1, &v);')
 edit('vk_exec_draw.c','vkCmdSetScissorWithCount(cb, 1, &r);','vkCmdSetScissor(cb, 0, 1, &r);')
 edit('vk_exec_draw.c','vkCmdBindVertexBuffers2(ex->cb, 0, 17, vb, vo, vsz, dyn ? NULL : vstr);','vkCmdBindVertexBuffers(ex->cb, 0, 17, vb, vo);')
 # Retired attachment views forget their framebuffer only after the existing
 # timeline retirement has made their use safe (vk_exec.c release callback).
 edit('vk_exec.c','vkDestroyImageView(dev, l->v[i], NULL);','{vk_rp_forget_view(l->v[i]);vkDestroyImageView(dev, l->v[i], NULL);}')

 # A captured shader reads a formatless storage image but its translator omitted
 # the required capability. The phone reports shaderStorageImageReadWithoutFormat.
 # Full-pool shadows allocated several GiB on Mali and triggered a confirmed
 # LOW_MEMORY termination. Materialize actual NVN buffer/binding ranges instead.
 shutil.copy2(tracked/'android_pool.inc',runtime/'android_pool.inc')
 edit('vk_memory.c','    const pool_t *key;','    int android_lazy,android_retired; struct PoolRec *android_children,*android_next;\n    const pool_t *key;')
 edit('vk_memory.c','static int shadow_pool(VkCtx *c, PoolRec *r, uint64_t addr, uint64_t size);','static int shadow_pool(VkCtx *c, PoolRec *r, uint64_t addr, uint64_t size);\nstatic int android_materialize(uint64_t,uint64_t);')
 # On kernels without asynchronous userfaultfd WP, use the existing guarded
 # region freeze/thaw mechanism. Stamp the WHOLE region on every thaw, so
 # several shadows and texture snapshots sharing that region see its writes.
 # Protect before copying; a concurrent CPU write thaws it and is picked up on
 # the next sync. Refused protections remain dirty and are copied as before.
 edit('vk_memory.c','void vk_guest_written(uint64_t addr, uint64_t size) {', '''// gen_lock held. Failed protection remains conservatively dirty.
static int android_stamp_untracked(uint64_t lo,uint64_t hi,uint32_t generation) {
    const char *fallback=getenv("NEBBY_SHADOW_FREEZE");
    if(!fallback || !atoi(fallback))return 0;
    for(uint64_t region=lo&~((1ull<<REG_SHIFT)-1);region<hi;region+=1ull<<REG_SHIFT) {
        if(!mem_frozen(region)) {
            mem_freeze(region);
            stamp_range(region,region+(1ull<<REG_SHIFT),generation);
        }
    }
    return 1;
}
void vk_guest_written(uint64_t addr, uint64_t size) {''')
 edit('vk_memory.c','if (n == UINT64_MAX) { tracked = 0; break; }','if (n == UINT64_MAX) { tracked = android_stamp_untracked(lo,hi,g); break; }')
 # snap_regions uses a/b rather than lo/hi.
 edit('vk_memory.c','uint64_t n = ww_query(a, b - a);\n            if (n == UINT64_MAX) { tracked = android_stamp_untracked(lo,hi,g); break; }','uint64_t n = ww_query(a, b - a);\n            if (n == UINT64_MAX) { tracked = android_stamp_untracked(a,b,g); break; }')
 edit('vk_memory.c','        if (n == UINT64_MAX) return 0;','        if (n == UINT64_MAX) return android_stamp_untracked(lo,hi,g);')
 edit('vk_memory.c','        ok = import_pool(c, r, (uintptr_t)p->mem, p->size);','''        r->android_lazy=1; r->import_lo=(uintptr_t)p->mem;r->import_hi=r->import_lo+p->size;ok=1;
        rt_log("Android lazy CPU pool %#llx+%#llx: GPU backing deferred until a buffer is used",(unsigned long long)r->lo,(unsigned long long)r->size);''')
 edit('vk_memory.c','int vk_mem_resolve(uint64_t addr, uint64_t size, VkMemSpan *out) {','int vk_mem_resolve(uint64_t addr, uint64_t size, VkMemSpan *out) {\n    if(!android_materialize(addr,size)){memset(out,0,sizeof *out);return 0;}')
 edit('vk_memory.c','    if (r && r->mstate == MS_ON) mirror_forget(r);','''    PoolRec *children=r?r->android_children:NULL;
    for(PoolRec *ch=children;ch;ch=ch->android_next){pidx_remove(&pool_index,ch->key,NULL);shadow_forget(ch);}
    if (r && r->mstate == MS_ON) mirror_forget(r);''')
 edit('vk_memory.c','    // A mirrored pool\'s record and buffers outlive','    for(PoolRec *ch=children;ch;){PoolRec *next=ch->android_next;destroy_rec(c,ch);ch=next;}\n    // A mirrored pool\'s record and buffers outlive')
 p=runtime/'vk_memory.c';p.write_text(p.read_text()+'\n#include "android_pool.inc"\n')
 edit('nvn_api_core.c','    *o = (buf_t){BUF_MAGIC, s->pool, s->off, s->size};','''    *o = (buf_t){BUF_MAGIC, s->pool, s->off, s->size};
    extern void vk_android_buffer_range(const void*,uint64_t,uint64_t);
    vk_android_buffer_range(o,(uintptr_t)s->pool->mem+(uint64_t)s->off,s->size);''')
 edit('nvn_api_core.c','NVN_API(nvnBufferFinalize) { memset(arg_p(c, 0), 0, sizeof(buf_t)); }','NVN_API(nvnBufferFinalize) { extern void vk_android_buffer_forget(const void*);vk_android_buffer_forget(arg_p(c,0));memset(arg_p(c, 0), 0, sizeof(buf_t)); }')
 edit('vk_exec_draw.c','if (!addr || !vk_mem_resolve(addr, 1, &sp))','if (!addr || !vk_mem_resolve(addr, size && size<max?size:max, &sp))')
 edit('vk_exec_draw.c','vk_mem_resolve(r->address, 1, &sp)','vk_mem_resolve(r->address, r->size?r->size:1, &sp)')
 edit('vk_exec_xfer.c','vk_mem_resolve(src, 1, &s) || !vk_mem_resolve(dst, 1, &d)','vk_mem_resolve(src, left, &s) || !vk_mem_resolve(dst, left, &d)')
 edit('vk_exec_xfer.c','vk_mem_resolve(dst, 1, &d)','vk_mem_resolve(dst, left, &d)')

 # Shadow allocation padding is not part of the logical Android buffer range.
 edit('vk_memory.c','h->end = r->import_hi','h->end = r->android_lazy ? r->import_hi : r->lo+r->size')
 edit('vk_memory.c','out->avail = r->import_hi - addr;','out->avail = (r->android_lazy ? r->import_hi : r->lo+r->size) - addr;')
 # Present upright content: request compositor rotation instead of declaring
 # that the unrotated blit already includes the surface's current rotation.
 edit('gfx_present.c','.preTransform = caps.currentTransform,','.preTransform = (caps.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR : caps.currentTransform,')
 edit('gfx_present.c','    if (!ext.width || !ext.height) return 0;','''    rt_log("Android surface: client %dx%d extent %ux%u current transform %#x supported %#x",cw,ch,ext.width,ext.height,caps.currentTransform,caps.supportedTransforms);
    if (!ext.width || !ext.height) return 0;''')

 edit('gfx_present.c','.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,','.compositeAlpha = (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR : (VkCompositeAlphaFlagBitsKHR)(caps.supportedCompositeAlpha & (~caps.supportedCompositeAlpha+1)),')
 # Identity presentation intentionally differs from the native transform.
 # Android reports SUBOPTIMAL for that valid compositor path every frame;
 # resize/lifecycle events and OUT_OF_DATE still recreate the swapchain.
 edit('gfx_present.c','if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR) plat_xchg32(&g_dirty, 1);','if (r == VK_ERROR_OUT_OF_DATE_KHR) plat_xchg32(&g_dirty, 1);')
 edit('gfx_present.c','    if (r == VK_SUBOPTIMAL_KHR) plat_xchg32(&g_dirty, 1);','    // Android identity presentation may remain SUBOPTIMAL until rotation changes.')
 # Capture actual dispatch dimensions and input IDs, distinct from unused
 # compute shaders compiled speculatively during prewarm.
 edit('vk_exec_draw.c','    vkCmdDispatch(ex->cb, (uint32_t)d->x, (uint32_t)d->y, (uint32_t)d->z);','''    {uint32_t local[3];gfx_shader_local_size(cs,local);
     const uint8_t *id=gfx_shader_input_id(cs);
     if(getenv("NEBBY_GPU_TRACE")&&atoi(getenv("NEBBY_GPU_TRACE")))rt_log("Android dispatch frame %llu groups %d,%d,%d local %u,%u,%u shader %02x%02x%02x%02x",(unsigned long long)gfx_counters.frames,d->x,d->y,d->z,local[0],local[1],local[2],id[0],id[1],id[2],id[3]);}
    vkCmdDispatch(ex->cb, (uint32_t)d->x, (uint32_t)d->y, (uint32_t)d->z);''')
 # Temporary GPU fault localization: begin serial completion checks at the
 # first coarsened compute dispatch, retaining every real command and result.
 edit('vk_exec.c','static void walk(VkExec *ex, const op_hdr *h, int depth) {','int pokopia_gpu_debug_active;\nstatic void walk(VkExec *ex, const op_hdr *h, int depth) {')
 edit('vk_exec.c','        const void *a = nvn_op_payload(h);','        int before_recorded=ex->recorded;\n        const void *a = nvn_op_payload(h);')
 edit('vk_exec.c','        if (split_draws >= split_n) maybe_split(ex);','''        if(pokopia_gpu_debug_active && ex->recorded!=before_recorded && h->op!=OP_CALL) {
            static unsigned checkpoint;
            rt_log("Android GPU checkpoint %u frame %llu op %s submitting",++checkpoint,(unsigned long long)gfx_counters.frames,nvn_op_name(h->op));
            vk_exec_barrier(ex);
            ex->cb=vk_sync_split();
            vk_queue_lock();VkResult checked=vkQueueWaitIdle(vk_ctx()->gfx_queue);vk_queue_unlock();
            if(checked!=VK_SUCCESS)rt_fatal("Android GPU checkpoint %u op %s failed %d",checkpoint,nvn_op_name(h->op),checked);
            rt_log("Android GPU checkpoint %u complete",checkpoint);
            part_start=ex->recorded;part_t0=kern_now_ns();split_draws=0;
            ex->dirty=VK_EXEC_DIRTY_ALL;vk_exec_draw_new_cb();
        }
        if (split_draws >= split_n) maybe_split(ex);''')
 edit('vk_exec_draw.c','     const uint8_t *id=gfx_shader_input_id(cs);','     extern int pokopia_gpu_debug_active;if((uint64_t)local[0]*local[1]*local[2]>=512)pokopia_gpu_debug_active=1;\n     const uint8_t *id=gfx_shader_input_id(cs);')
 # Shadow CPU ownership waits are implemented in shared vk_memory.c.
 edit('vk_exec.c','if(pokopia_gpu_debug_active && ex->recorded!=before_recorded && h->op!=OP_CALL)', 'if(pokopia_gpu_debug_active && getenv("NEBBY_GPU_SYNC_MODE") && atoi(getenv("NEBBY_GPU_SYNC_MODE"))==1 && ex->recorded!=before_recorded && h->op!=OP_CALL)')


 edit('vk.h','void vk_pool_fini(pool_t *p);',"void vk_android_retryable(int);\nint vk_android_migration_pending(void);\nvoid vk_android_migrate(void);\nvoid vk_pool_fini(pool_t *p);")
 edit('vk_exec.c','        int before_recorded=ex->recorded;','''        int retryable=h->op==OP_DRAW||h->op==OP_DRAW_IDX||h->op==OP_DRAW_IDX_IND||h->op==OP_DISPATCH||h->op==OP_DISPATCH_IND||h->op==OP_UPDATE_UB;
        vk_android_retryable(retryable);
        int before_recorded=ex->recorded;''')
 edit('vk_exec.c','        if(pokopia_gpu_debug_active && getenv("NEBBY_GPU_SYNC_MODE")','''        vk_android_retryable(0);
        if(vk_android_migration_pending()) {
            // Guest draw/dispatch was withheld during preparation. Complete
            // its valid prefix, migrate shared storage, rebuild all bindings.
            vk_exec_barrier(ex);ex->cb=vk_sync_split();
            vk_queue_lock();VkResult drained=vkQueueWaitIdle(vk_ctx()->gfx_queue);vk_queue_unlock();
            if(drained!=VK_SUCCESS)rt_fatal("Android backing migration drain failed %d",drained);
            vk_android_migrate();part_start=ex->recorded;part_t0=kern_now_ns();split_draws=0;
            ex->dirty=VK_EXEC_DIRTY_ALL;vk_exec_draw_new_cb();
            continue; // retry the same guest op; none of its GPU work was lost
        }
        if(pokopia_gpu_debug_active && getenv("NEBBY_GPU_SYNC_MODE")''')
 # Only guest draws/dispatches in this file; native texture decode/upload work
 # is never suppressed. The same guest command is retried after migration.
 p=runtime/'vk_exec_draw.c';lines=p.read_text().splitlines(True);out=[]
 for line in lines:
  if line.lstrip().startswith(('vkCmdDraw(','vkCmdDrawIndexed(','vkCmdDrawIndexedIndirect(','vkCmdDispatch(','vkCmdDispatchIndirect(')):
   out.append(' '*(len(line)-len(line.lstrip()))+'if(vk_android_migration_pending())return;\n')
  out.append(line)
 p.write_text(''.join(out))
 edit('vk_memory.c','    for (int i = 0; i < pool_index.n; i++) destroy_rec(c, pool_index.e[i].buf);','''    for(int i=0;i<pool_index.n;i++) {
        PoolRec *parent=pool_index.e[i].buf;
        if(parent->android_lazy)for(PoolRec *ch=parent->android_children;ch;){PoolRec *next=ch->android_next;if(ch->android_retired)destroy_rec(c,ch);ch=next;}
    }
    for (int i = 0; i < pool_index.n; i++) destroy_rec(c, pool_index.e[i].buf);''')
 # Diagnose early and intra-submission faults as well as the later transition.
 edit('vk_exec.c','int pokopia_gpu_debug_active;','int pokopia_gpu_debug_active=1;')
 edit('vk_device.c','    if (validate) ext[n_ext++] = VK_EXT_DEBUG_UTILS_EXTENSION_NAME;','''    if (validate) {
        ext[n_ext++] = VK_EXT_DEBUG_UTILS_EXTENSION_NAME;
        ext[n_ext++] = VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME;
    }''')
 edit('vk_device.c','    rdoc_init();','''    VkValidationFeatureEnableEXT sync_check=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT;
    VkValidationFeaturesEXT validation_features={.sType=VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT,.enabledValidationFeatureCount=1,.pEnabledValidationFeatures=&sync_check};
    if(validate)ci.pNext=&validation_features;
    rdoc_init();''')

 edit('vk_exec.c','atoi(getenv("NEBBY_GPU_SYNC_MODE"))==1','(atoi(getenv("NEBBY_GPU_SYNC_MODE"))==1||atoi(getenv("NEBBY_GPU_SYNC_MODE"))>=4)')
 edit('gfx_present.c','    VkResult r = vkQueuePresentKHR(vk_ctx()->gfx_queue, &pi);','''    int queue_trace=getenv("NEBBY_GPU_SYNC_MODE")&&atoi(getenv("NEBBY_GPU_SYNC_MODE"))>=3;
    int verbose_trace=getenv("NEBBY_GPU_TRACE")&&atoi(getenv("NEBBY_GPU_TRACE"));
    if(queue_trace&&verbose_trace)rt_log("Android presentation image %u begin",g_flip_idx);
    VkResult r = vkQueuePresentKHR(vk_ctx()->gfx_queue, &pi);
    if(queue_trace) {
        if(r==VK_SUCCESS||r==VK_SUBOPTIMAL_KHR){VkResult idle=vkQueueWaitIdle(vk_ctx()->gfx_queue);if(idle!=VK_SUCCESS)r=idle;}
        if(verbose_trace||(r!=VK_SUCCESS&&r!=VK_SUBOPTIMAL_KHR))rt_log("Android presentation image %u complete %d",g_flip_idx,r);
    }''')
