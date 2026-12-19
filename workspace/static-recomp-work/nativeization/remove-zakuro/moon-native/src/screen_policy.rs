// Moon EUR 1.0 UI registry: retail UIViewManager/GetInstance 0x357638,
// RemoveUIView 0x2e7108 (32 slots); UIResponder flags +0x2d/+0x30.
// Presentation only. Retail layouts and input handlers retain ownership.
use pokemon3ds_runtime::process::owner::NativeProcess;

fn passive(owner: &str, relative: u32) -> bool {
    owner == "FieldRo" || relative == 0x00616b9c ||
        (owner == "FieldMenu" && matches!(relative, 0x143d8 | 0x142c0))
}
fn name(value: &str) -> &str { value.strip_suffix(".cro").unwrap_or(value) }
// Field menus have separate single-screen stages even though all of them keep
// the retail lower screen and input handlers authoritative. The stage only
// selects host framing; it never fabricates party, summary or bag contents.
fn x_menu(owner: &str, relative: u32) -> bool { owner == "FieldMenu" && relative == 0x14348 }
fn field_menu(module: &str) -> Option<u32> {
    match name(module) {
        "PokeList" | "PokeViewer" => Some(7),
        "Bag" | "FieldBag" => Some(8),
        "Pokedex" | "Config" | "Save" | "LangSelect" => Some(2),
        _ => None,
    }
}
pub fn context(process: &NativeProcess) -> u32 {
    let modules = &process.loader.loader.registry.modules;
    let has = |wanted| modules.iter().any(|m| name(&m.name) == wanted);
    // Battle UI is relocated at the real draw boundary, never by scanout copy.
    if has("Battle") || has("TitleMenu") || (has("MovieLib") && !has("FieldRo")) { return 1; }
    for stage in [7, 8, 2] {
        if modules.iter().any(|m| field_menu(&m.name) == Some(stage)) { return stage; }
    }
    let word = |address: u32| {
        let mut bytes = [0; 4];
        process.memory.read_bytes(address, &mut bytes).then(|| u32::from_le_bytes(bytes))
    };
    let Some(manager) = word(0x00357644).and_then(word).filter(|v| *v != 0) else { return 6; };
    for slot in 0..=32 {
        let Some(view) = manager.checked_add(slot * 4).and_then(word).filter(|v| *v != 0) else { continue; };
        let Some(vtable) = word(view) else { continue; };
        let module = modules.iter().find(|m| vtable >= m.base && vtable - m.base < m.size);
        let owner = module.map_or("static", |m| name(&m.name));
        let relative = module.map_or(vtable, |m| vtable - m.base);
        let read = |offset| view.checked_add(offset).and_then(word).unwrap_or(0);
        if !passive(owner, relative) && read(0x2c) & 0xff00 != 0 &&
            read(0x30) & 255 != 0 && (slot == 32 || read(0x6c) & 255 != 0) {
            if x_menu(owner, relative) { return 9; }
            if std::env::var_os("MOON_SCREEN_POLICY_TRACE").is_some() {
                eprintln!("MOON_MODAL_VIEW owner={owner} relative={relative:08x} slot={slot}");
            }
            return 2;
        }
    }
    // Idle overworld: top screen full, Rotom Dex/minimap as a detached lower
    // overlay. Battle/title still take the NormalSingleScreen path above.
    6
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test] fn rotom_and_top_dialogue_are_not_modal() {
        assert!(passive("FieldMenu", 0x143d8));
        assert!(passive("FieldMenu", 0x142c0));
        assert!(passive("static", 0x616b9c));
        assert!(!passive("FieldMenu", 0x14348));
        assert!(!passive("Bag", 0));
    }
    #[test] fn xmenu_is_a_distinct_stage() {
        assert!(x_menu("FieldMenu", 0x14348));
        assert!(!x_menu("FieldMenu", 0x143d8));
        assert!(!x_menu("Bag", 0x14348));
    }
    #[test] fn field_menu_stages_are_distinct() {
        assert_eq!(field_menu("PokeList.cro"), Some(7));
        assert_eq!(field_menu("PokeViewer.cro"), Some(7));
        assert_eq!(field_menu("Bag.cro"), Some(8));
        assert_eq!(field_menu("FieldBag.cro"), Some(8));
        assert_eq!(field_menu("Pokedex.cro"), Some(2));
        assert_eq!(field_menu("Config.cro"), Some(2));
        assert_eq!(field_menu("FieldMenu.cro"), None);
    }
}
