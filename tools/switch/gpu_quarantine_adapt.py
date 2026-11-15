"""Pinned-source ownership hooks; never modifies the donor checkout."""
def replace_once(text, old, new):
    assert text.count(old)==1, (old,text.count(old))
    return text.replace(old,new)


def apply_quarantine(backend, out):
    include='\n#include "nebby_gpu_quarantine.h"\n'
    device=(out/'gfx_deko3d_device.cpp').read_text()
    device=replace_once(device,'#include "gfx_deko3d_device.h"',
                        '#include "gfx_deko3d_device.h"'+include+'#include <stdexcept>\n')
    device=replace_once(device,'        for (int waited = 0; waited < 5; ++waited) {',
                        '        const uint64_t quarantineToken = NebbyQuarantineFenceToken(mSlot);\n'
                        '        bool completed = false;\n        for (int waited = 0; waited < 5; ++waited) {')
    device=replace_once(device,'            if (result == DkResult_Success) {\n                break;',
                        '            if (result == DkResult_Success) {\n                completed = true;\n                break;')
    device=replace_once(device,'        slot.Fenced = false;', '''        if (!completed) {
            Log("MOON_GPU_SLOT_UNSAFE refusing arena reuse after failed fence waits");
            throw std::runtime_error("GPU slot fence did not complete; arenas preserved");
        }
        NebbyQuarantineComplete(mSlot,quarantineToken);
        slot.Fenced = false;''')
    device=replace_once(device,'    slot.StreamBlock = 0;',
                        '    NebbyQuarantineBegin(mSlot);\n    slot.StreamBlock = 0;')
    device=replace_once(device,'    slot.Fenced = true;',
                        '    slot.Fenced = true;\n    NebbyQuarantineSubmit(mSlot);')
    (out/'gfx_deko3d_device.cpp').write_text(device)
    for name in ['gfx_deko3d_pica_resources.cpp','gfx_deko3d_ui.cpp',
                 'gfx_deko3d_pica_targets.cpp']:
        src=(out/name).read_text() if (out/name).exists() else (backend/name).read_text()
        first=src.index('\n',src.index('#include '))
        src=src[:first]+include+src[first:]
        src=src.replace('dkMemBlockDestroy(', 'Fast::Deko3d::NebbyQuarantineDestroy(')
        src=src.replace('mResources->FreeImageSlot(', 'Fast::Deko3d::NebbyQuarantineFree(*mResources, ')
        src=src.replace('mResources.FreeImageSlot(', 'Fast::Deko3d::NebbyQuarantineFree(mResources, ')
        if name=='gfx_deko3d_pica_resources.cpp':
            src=src.replace('mImageSlots.Free(texture.ImageSlot);',
                            'NebbyQuarantineFree(*this, texture.ImageSlot);')
            src=replace_once(src,'    mSamplerDescriptorsGpu = mImageDescriptorsGpu + kMaxImages * kDescriptorBytes;',
                             '    mSamplerDescriptorsGpu = mImageDescriptorsGpu + kMaxImages * kDescriptorBytes;\n'
                             '    NebbyQuarantineSources(mImageDescriptors, mSamplerDescriptors);')
            src=replace_once(src,'    mDevice = nullptr;',
                             '    NebbyQuarantineDrain(); // caller has already waited idle\n    mDevice = nullptr;')
        (out/name).write_text(src)
    draw=(out/'gfx_deko3d_pica_draw.cpp').read_text()
    draw=replace_once(draw,'#include "nebby_depth_alias_impl.h"',
                      '#include "nebby_gpu_quarantine.h"\n#include "nebby_depth_alias_impl.h"')
    draw=replace_once(draw,'    const PicaTargetKey key = MakePicaTargetKey(draw);', '''    const PicaTargetKey key = MakePicaTargetKey(draw);
    Deko3d::NebbyQuarantineSelect(key.ColorAddress,key.DepthAddress,key.Width,key.Height,
        draw.VertexShaderKey,draw.DepthTestEnabled,draw.DepthWriteEnabled,draw.VertexCount,
        key.ColorFormat,key.DepthFormat);''')
    draw=replace_once(draw,'void GfxRenderingAPIDeko3d::FlushPicaInvalidations() {', '''void GfxRenderingAPIDeko3d::FlushPicaInvalidations() {
    const bool immutableDescriptors=Deko3d::NebbyQuarantineBind(mDevice);''')
    draw=replace_once(draw,'    if (mResources.TakeInvalidate()) {',
                      '    if (mResources.TakeInvalidate() || immutableDescriptors) {')
    draw=replace_once(draw,'    mTargets.Reset();',
                      '    mTargets.Reset();\n    Deko3d::NebbyQuarantineDrain(); // existing reset WaitIdle covers all recorded resources')
    (out/'gfx_deko3d_pica_draw.cpp').write_text(draw)
