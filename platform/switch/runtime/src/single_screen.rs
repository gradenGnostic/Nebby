use pokemon3ds_runtime::process::owner::NativeProcess;
unsafe extern "C" {
    fn nebby_single_screen_enabled() -> i32;
    fn nebby_single_screen_context(context: u32);
    fn nebby_single_screen_battle_module(base: u32, size: u32);
}
pub fn update(process: &NativeProcess) {
    if unsafe { nebby_single_screen_enabled() } == 0 { return; }
    let battle = process.loader.loader.registry.modules.iter().find(|m|
        m.name.eq_ignore_ascii_case("battle.cro") || m.name.eq_ignore_ascii_case("battle"));
    let (base, size) = battle.map_or((0,0), |m| (m.base,m.size));
    unsafe {
        nebby_single_screen_battle_module(base,size);
        nebby_single_screen_context(crate::moon_screen_policy::context(process));
    }
}
