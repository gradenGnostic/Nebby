from pathlib import Path
import subprocess
import tempfile
import unittest
from build_moon import ROOT, DEFAULT_CODE
from build_single_screen import route_symbol,adapt_scanout,adapt_texture_capacity


class SingleScreenTests(unittest.TestCase):
    def test_texture_working_set_bounds_and_fail_closed_adaptation(self):
        source='64U << 20, 256, [](const auto& e) {'
        self.assertEqual(adapt_texture_capacity(source),source.replace('256','1024'))
        with self.assertRaises(AssertionError):adapt_texture_capacity('changed source')
        with tempfile.TemporaryDirectory() as tmp:
            binary=Path(tmp)/'cache'
            subprocess.run(['c++','-std=c++20','-O2','-Wall','-Wextra','-Werror',
                            '-Iplatform/switch/pica/include','tools/switch/test_texture_working_set.cpp',
                            '-o',str(binary)],cwd=ROOT,check=True)
            subprocess.run([str(binary)],check=True)
    def test_layout_state_touch_and_pair(self):
        with tempfile.TemporaryDirectory() as tmp:
            for name,compiler,flags,sources in [
                ('layout','cc',['-std=gnu11','-Iplatform/switch/runtime'],
                 ['tools/switch/test_single_screen.c','platform/switch/runtime/single_screen.c']),
                ('pair','c++',['-std=c++20','-Iplatform/switch/pica/include'],['tools/switch/test_screen_pair.cpp'])]:
                output=Path(tmp)/name
                subprocess.run([compiler,'-O2','-Wall','-Wextra','-Werror',*flags,*sources,'-lm','-o',str(output)],cwd=ROOT,check=True)
                subprocess.run([str(output)],check=True)

    def test_existing_battle_adapter(self):
        with tempfile.TemporaryDirectory() as tmp:
            output=Path(tmp)/'battle'
            original=ROOT/'workspace/static-recomp-work/nativeization/remove-zakuro/moon-native'
            subprocess.run(['cc','-std=gnu11','-O2','-Wno-unused-function','-I'+str(DEFAULT_CODE),'-I'+str(original),
                            '-I'+str(ROOT/'workspace/static-recomp-work/native-renderer/moon_adapter'),
                            'scripts/test-moon-battle-ui.c',str(original/'battle_ui.c'),'-lm','-o',str(output)],cwd=ROOT,check=True)
            subprocess.run([str(output)],check=True)

    def test_real_dispatch_partition_and_no_camera_conflict(self):
        self.assertEqual(route_symbol(),'f_00309E8C')
        source=(ROOT/'platform/switch/moon/input.c').read_text()
        self.assertIn('presentation_pressed & HidNpadButton_ZL',source)
        self.assertIn('presentation_pressed & HidNpadButton_ZR',source)
        self.assertIn('historical_pressed & HidNpadButton_StickR',source)
        self.assertIn('modern_camera_host_stick',source)

    def test_scanout_adaptation_is_presentation_only_and_fail_closed(self):
        source='''    const PicaScanoutPlacement placement =
        PlanPicaScanout(plan.OutputWidth, plan.OutputHeight, display.AllocHeight, allocScale, windowWidth, windowHeight);
    if (overlay) {
    if (transfer.InputPhysicalAddress == key->ColorAddress && mPicaLean && display->LastCopy.Valid() && display->LastCopy == copy) {
'''
        adapted=adapt_scanout(source)
        self.assertIn('moon_screen_bottom(mode==0)',adapted)
        self.assertIn('overlay && !nebby_single_screen_enabled()',adapted)
        self.assertIn('return reject("single-screen snapshot missing")',adapted)
        self.assertIn('if (nebby_single_screen_snapshot_presenting() ||',adapted)
        self.assertNotIn('WaitIdle',adapted)
        self.assertNotIn('ClearDepth',adapted)
        with self.assertRaises(AssertionError):adapt_scanout('changed donor')

    def test_modal_bridge_and_frame_failure_regression(self):
        source=(ROOT/'platform/switch/frontend/moon_deko_frontend.cpp').read_text()
        composition=source[source.index('bool composed=view.Present;'):source.index('if (composed) {')]
        # These desktop fields caused status UNSUPPORTED_PRESENTATION in v39.
        self.assertNotIn('.PresentationRegion=',composition)
        self.assertNotIn('.PresentationOpaque=',composition)
        self.assertNotIn('.PresentationAspect=',composition)
        self.assertIn('~SnapshotScope(){nebby_single_screen_snapshot_present(0);}',composition)
        failure=composition[composition.index('if(!success) {'):]
        self.assertIn('nebby_pica_end_frame',failure)
        self.assertIn('nebby_pica_finish_render',failure)
        self.assertIn('gRuntime.frameStarted=false',failure)
        self.assertIn('gRuntime.screenPair.Clear();',composition)
        self.assertIn('if(nativeBattle)top.AfterDrawSubmissionId=gRuntime.resolved;',composition)
        self.assertIn('presentSnapshot(top,!nativeBattle)',composition)
        self.assertIn('presentSnapshot(bottom,true)',composition)

    def test_snapshot_copy_decision_uses_captured_image_not_new_producer(self):
        # Execute the actual adapted conditions with stand-in GPU metadata.
        # A later bottom draw may change the shared source Version; snapshot
        # presentation must still sample the earlier captured top display.
        original=(ROOT/'build/switch/pica/generated/gfx_deko3d_pica_draw.cpp')
        if not original.is_file():self.skipTest('restored pinned donor required')
        adapted=adapt_scanout(original.read_text())
        start=adapted.index('    if (nebby_single_screen_snapshot_presenting() && !display->LastCopy.Valid())')
        end=adapted.index('        // A presentation re-submits',start)
        conditions=adapted[start:end]
        program='''
#include <cassert>
static bool replay;
bool nebby_single_screen_snapshot_presenting(){return replay;}
struct Copy {bool valid;int version;bool Valid()const{return valid;}
 bool operator==(const Copy& b)const{return version==b.version;}};
struct Display {Copy LastCopy;} image;
struct Transfer {unsigned InputPhysicalAddress;} transfer;
struct Key {unsigned ColorAddress;} target;
int decision(bool cached,bool same,bool alias,bool snapshot){
 replay=snapshot;image.LastCopy={cached,1};auto* display=&image;
 Copy copy={true,same?1:2};auto* key=&target;key->ColorAddress=100;
 transfer.InputPhysicalAddress=alias?108:100;bool mPicaLean=true;
 auto reject=[](const char*){return -1;};
'''+conditions+'''return 1;}return 0;}
int main(){
 assert(decision(true,false,true,true)==1); // explicit replay, changed alias producer
 assert(decision(false,false,true,true)==-1); // cannot fabricate uncaptured image
 assert(decision(true,false,true,false)==0); // real alias transfer MUST still copy
 assert(decision(true,false,false,false)==0); // real changed producer still copies
 assert(decision(true,true,false,false)==1); // accepted original reuse unchanged
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            src=Path(tmp)/'test.cpp';exe=Path(tmp)/'test';src.write_text(program)
            subprocess.run(['c++','-std=c++20','-Wall','-Wextra','-Werror',str(src),'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)


if __name__=='__main__':unittest.main()
