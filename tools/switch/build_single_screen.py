"""Isolated Switch port of Moon's existing native single-screen adapters.

Replace only the scanout object in a COPY of the accepted PICA archive and
the frontend composition object in a COPY of its frontend archive. Preserve
the accepted libraries, generator outputs and original mod sources untouched.
"""
from pathlib import Path
import hashlib
import json
import os
import re
import shutil
import subprocess
from build_moon import ROOT, OUT, DEFAULT_CODE, run

UI_SYMBOLS=('f_003113F4','f_00350018','f_001091B0','f_002A79B8',
            'f_002A0850','f_002A0900','f_002E6C68','f_002E6D24')


def route_symbol():
    entries=(DEFAULT_CODE/'entries.c').read_text()
    match=re.search(r'\{0x0030A210u,\s*(\w+)\}',entries)
    if not match:raise RuntimeError('Pinned native layout route continuation missing')
    return match[1]


def build_ui_objects(sdk,env,build,flags,log):
    original=ROOT/'workspace/static-recomp-work/nativeization/remove-zakuro/moon-native'
    source=(original/'battle_ui.c').read_text()
    # Recompiler function partitioning differs from the desktop archive. Resolve
    # the BODY which actually owns 0x0030A210; do not wrap a similarly named but
    # unrelated generated function and call that an installed mod.
    route=route_symbol()
    assert source.count('__real_f_0030B5D0')==2 and source.count('__wrap_f_0030B5D0')==1
    source=source.replace('__real_f_0030B5D0','__real_'+route).replace('__wrap_f_0030B5D0','__wrap_'+route)
    # Generated copy retains relative includes via explicit source-directory
    # include paths. Normalize the one relative cross-directory include only.
    canvas=ROOT/'workspace/static-recomp-work/native-renderer/moon_adapter/battle_canvas.h'
    source=source.replace('"../../../native-renderer/moon_adapter/battle_canvas.h"','"battle_canvas.h"')
    adapted=build/'battle_ui_switch.c';adapted.write_text(source)
    objects=[]
    for src in [adapted,original/'ui_projection.c']:
        obj=build/(src.stem+'.o')
        run([sdk/'devkitA64/bin/aarch64-none-elf-gcc',*flags,'-I'+str(DEFAULT_CODE),
             '-I'+str(original),'-I'+str(canvas.parent),'-Wall','-Wextra','-c',src,'-o',obj],env,log)
        objects.append(obj)
    symbols=(*UI_SYMBOLS,route)
    (build/'single-screen-ui-manifest.json').write_text(json.dumps({
        'symbols':symbols,'native_route_continuation':'0x0030A210','native_route_body':route,
        'original_battle_ui_sha256':hashlib.sha256((original/'battle_ui.c').read_bytes()).hexdigest(),
        'adapted_battle_ui_sha256':hashlib.sha256(adapted.read_bytes()).hexdigest(),
        'scene_projection':'accepted retail, no perspective override','battle_art':'original-retail'},indent=2)+'\n')
    return objects,['-Wl,--wrap='+s for s in symbols],symbols


def adapt_scanout(source):
    anchor='    const PicaScanoutPlacement placement =\n        PlanPicaScanout(plan.OutputWidth, plan.OutputHeight, display.AllocHeight, allocScale, windowWidth, windowHeight);'
    assert source.count(anchor)==1,'Pinned scanout boundary changed'
    replacement=anchor.replace('const PicaScanoutPlacement','PicaScanoutPlacement')+'''
    if (nebby_single_screen_enabled()) {
        const auto mode=nebby_single_screen_mode();
        // Preserve the pinned donor transfer ABI. The existing C bridge does
        // not forward desktop PresentationRegion/PresentationOpaque fields.
        const bool bottom=plan.OutputHeight==320;
        const auto fit=bottom?moon_screen_bottom(mode==0):moon_screen_top(mode==0);
        placement.Viewport.X=static_cast<uint32_t>(std::lround(fit.x));
        placement.Viewport.Y=static_cast<uint32_t>(std::lround(fit.y));
        placement.Viewport.Width=static_cast<uint32_t>(std::lround(fit.width));
        placement.Viewport.Height=static_cast<uint32_t>(std::lround(fit.height));
        placement.CoversWindow=false;
    }
'''
    source=source.replace(anchor,replacement)
    assert source.count('    if (overlay) {')==1
    source=source.replace('    if (overlay) {','    if (overlay && !nebby_single_screen_enabled()) {')
    copy_anchor='    if (transfer.InputPhysicalAddress == key->ColorAddress && mPicaLean && display->LastCopy.Valid() && display->LastCopy == copy) {'
    assert source.count(copy_anchor)==1,'Pinned snapshot-copy boundary changed'
    source=source.replace(copy_anchor, '''    if (nebby_single_screen_snapshot_presenting() && !display->LastCopy.Valid())
        return reject("single-screen snapshot missing");
    if (nebby_single_screen_snapshot_presenting() ||
        (transfer.InputPhysicalAddress == key->ColorAddress && mPicaLean && display->LastCopy.Valid() && display->LastCopy == copy)) {''')
    return '#include "single_screen.h"\n#include "single_screen_layout.h"\n'+source


def adapt_texture_capacity(source):
    # Physical v40 tail: 256 entries, ~6 MiB, 7738 evictions. Keep exact byte
    # validation/64 MiB bound; allow the small-texture working set to stay resident.
    anchor='64U << 20, 256, [](const auto& e) {'
    assert source.count(anchor)==1,'Pinned texture snapshot budget boundary changed'
    return source.replace(anchor,'64U << 20, 1024, [](const auto& e) {')


def adapt_battle_shader_store(source):
    # Existing pinned GPL donor implementation; only the candidate pack path
    # changes. Never replace the shared accepted 69-stage pack for older builds.
    assert hashlib.sha256(source.encode()).hexdigest()=='82e00d79d5c7544a2d9fff7bb348349d9f453b40b6108f3d8f896416aab3437c'
    old='sdmc:/switch/oot3dre/shadercache/deko3d.pack'
    assert source.count(old)==1
    return source.replace(old,'sdmc:/switch/Pokemon_Moon_BattleAudio_v48/shaders/deko3d.pack')


def build_graphics(sdk,env,log,parallel=False,detail=False,live=False,capture=False,battle=False):
    dest=OUT/('battle-pica-v48' if battle else 'capture-pica-v47' if capture else 'live-pica-v46' if live else 'scheduler-pica-v45' if detail else 'parallel-pica-v44' if parallel else 'single-screen-v41');dest.mkdir(parents=True,exist_ok=True)
    base=OUT/'pica'
    runtime=Path(os.environ.get('NEBBY_PICA_RUNTIME',OUT/'restored-reference-sources/TriAevum-Switch'))
    if not (runtime/'include/fast/backends/gfx_deko3d.h').is_file():
        raise RuntimeError('Restore pinned deko3d donor runtime headers before building single-screen')
    generated=base/'generated/gfx_deko3d_pica_draw.cpp'
    manifest=(base/'source-manifest.txt').read_text()
    expected=re.search(r'([0-9a-f]{64})  .*/generated/gfx_deko3d_pica_draw\.cpp',manifest)
    assert expected and hashlib.sha256(generated.read_bytes()).hexdigest()==expected[1], 'Accepted renderer source changed'
    adapted=dest/'gfx_deko3d_pica_draw.cpp';adapted.write_text(adapt_scanout(generated.read_text()))
    queue=base/'generated/oot3d_native_pica_submission.cpp'
    assert hashlib.sha256(queue.read_bytes()).hexdigest()=='108a2911c6dd4c2e310c544e898f211804ff2d56e33df144b046dc590c6bdf9e'
    queue_copy=dest/queue.name;queue_copy.write_text(adapt_texture_capacity(queue.read_text()))
    # Same devkitA64/ARM64 target and Release optimization as the accepted build.
    common=['-O3','-DNDEBUG','-std=gnu++20','-march=armv8-a+crc+crypto','-mtune=cortex-a57',
            '-mtp=soft','-fPIE','-D__SWITCH__','-ffunction-sections','-fdata-sections',
            '-DIMGUI_USER_CONFIG="nebby_pica_imgui_config.h"','-DIMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS',
            '-include',str(ROOT/'platform/switch/pica/include/nebby_pica_imgui_config.h')]
    includes=[sdk/'libnx/include',runtime/'include',runtime/'src',runtime/'src/fast/backends',
              base/'generated',base/'_deps/imgui-src',base/'_deps/json-src/include',base/'_deps/stb',
              ROOT/'platform/switch/pica/include',ROOT/'platform/switch/runtime']
    donor=ROOT/'workspace/tools/external/triaevum'
    includes += [donor/'runtime/three_ds_recomp/include']
    for sub in ['native_pica_frontend','native_game_runtime','source_native_runtime',
                'native_a32_runtime/upstream','third_party/azahar_pica']:
        includes.append(donor/'tools/oot3d'/sub)
    includes += [ROOT/'workspace/static-recomp-work/native-renderer/moon_adapter/include',
                 OUT/'restored-reference-sources/fmt/include']
    archives=[]
    replacements=[
        ('libnebby_switch_pica.a',adapted,'gfx_deko3d_pica_draw.o',[]),
        ('libnebby_switch_moon_frontend.a',ROOT/'platform/switch/frontend/moon_deko_frontend.cpp',
         'moon_deko_frontend.o',['-O2','-DNEBBY_MOON_SINGLE_SCREEN=1']),
        ('libnebby_switch_moon_frontend.a',queue_copy,'oot3d_native_pica_submission.o',['-O2'])]
    if battle:
        shaders=dest/'gfx_deko3d_shaders.cpp'
        shaders.write_text(adapt_battle_shader_store((runtime/'src/fast/backends/gfx_deko3d_shaders.cpp').read_text()))
        replacements.append(('libnebby_switch_pica.a',shaders,'gfx_deko3d_shaders.o',[]))
    for archive,src,member,extra in replacements:
        obj=dest/member
        if parallel and member=='moon_deko_frontend.o':
            extra=[*extra,'-DNEBBY_MOON_PARALLEL_PICA=1']
            if detail:extra.append('-DNEBBY_MOON_DETAIL_PROFILE=1')
            if capture:extra.append('-DNEBBY_MOON_CAPTURE_FAST=1')
        compile_includes=includes
        if archive=='libnebby_switch_moon_frontend.a':
            # Frontend has the newer desktop view and crosses into the pinned
            # donor exclusively through the existing versioned C POD bridge.
            compile_includes=[donor/'runtime/three_ds_recomp/include',*includes]
        run([sdk/'devkitA64/bin/aarch64-none-elf-g++',*common,*extra,
             *['-I'+str(p) for p in compile_includes],'-c',src,'-o',obj],env,log)
        before=base/archive;after=dest/archive
        prior_replaced=[a['replaced_member'] for a in archives if a['archive']==archive]
        if not prior_replaced:shutil.copy2(before,after)
        ar=sdk/'devkitA64/bin/aarch64-none-elf-ar'
        members=subprocess.check_output([ar,'t',before]).decode().splitlines()
        assert members.count(member)==1, f'Accepted archive member changed: {member}'
        run([ar,'r',after,obj],env,log)
        assert subprocess.check_output([ar,'t',after]).decode().splitlines()==members
        unchanged=[]
        for item in members:
            if item==member or item in prior_replaced:continue
            a=subprocess.check_output([ar,'p',before,item]);b=subprocess.check_output([ar,'p',after,item])
            assert a==b,f'Unrelated archive member modified: {item}'
            unchanged.append(item)
        archives.append({'archive':archive,'replaced_member':member,'unchanged_members':unchanged,
                         'sha256':hashlib.sha256(after.read_bytes()).hexdigest()})
    for item in archives:item['sha256']=hashlib.sha256((dest/item['archive']).read_bytes()).hexdigest()
    (dest/'graphics-manifest.json').write_text(json.dumps({'archives':archives,
        'parallel_pica':parallel,
        'detail_profile':detail,
        'worker_header_sha256':hashlib.sha256((ROOT/'platform/switch/frontend/moon_render_worker.h').read_bytes()).hexdigest() if parallel else None,
        'base_scanout_source_sha256':expected[1],
        'texture_snapshot_entry_limit':1024,'texture_snapshot_byte_budget':64<<20,
        'base_queue_sha256':hashlib.sha256(queue.read_bytes()).hexdigest(),
        'adapted_scanout_source_sha256':hashlib.sha256(adapted.read_bytes()).hexdigest()},indent=2)+'\n')
    return dest/'libnebby_switch_moon_frontend.a',dest/'libnebby_switch_pica.a'
