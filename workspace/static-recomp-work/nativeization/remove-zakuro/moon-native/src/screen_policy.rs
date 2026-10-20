// Moon EUR 1.0 UI registry: retail UIViewManager/GetInstance 0x357638,
// RemoveUIView 0x2e7108 (32 slots); UIResponder flags +0x2d/+0x30.
// Presentation only. Retail layouts and input handlers retain ownership.
use pokemon3ds_runtime::process::owner::NativeProcess;

fn passive(owner: &str, relative: u32) -> bool {
    owner == "FieldRo" || relative == 0x00616b9c ||
        (owner == "FieldMenu" && matches!(relative, 0x143d8 | 0x142c0))
}
fn name(value: &str) -> &str { value.strip_suffix(".cro").unwrap_or(value) }
pub fn context(process: &NativeProcess) -> u32 {
    let modules = &process.loader.loader.registry.modules;
    let has = |wanted| modules.iter().any(|m| name(&m.name) == wanted);
    // Battle UI is relocated at the real draw boundary, never by scanout copy.
    if has("Battle") || has("TitleMenu") || (has("MovieLib") && !has("FieldRo")) { return 1; }
    if modules.iter().any(|m| matches!(name(&m.name),
        "FieldBag" | "Bag" | "PokeList" | "PokeViewer" | "Pokedex" | "Config" | "Save" | "LangSelect")) {
        return 2;
    }
    let word = |address: u32| {
        let mut bytes = [0; 4];
        process.memory.read_bytes(address, &mut bytes).then(|| u32::from_le_bytes(bytes))
    };
    let Some(manager) = word(0x00357644).and_then(word).filter(|v| *v != 0) else { return 1; };
    for slot in 0..=32 {
        let Some(view) = manager.checked_add(slot * 4).and_then(word).filter(|v| *v != 0) else { continue; };
        let Some(vtable) = word(view) else { continue; };
        let module = modules.iter().find(|m| vtable >= m.base && vtable - m.base < m.size);
        let owner = module.map_or("static", |m| name(&m.name));
        let relative = module.map_or(vtable, |m| vtable - m.base);
        let read = |offset| view.checked_add(offset).and_then(word).unwrap_or(0);
        if !passive(owner, relative) && read(0x2c) & 0xff00 != 0 &&
            read(0x30) & 255 != 0 && (slot == 32 || read(0x6c) & 255 != 0) { return 2; }
    }
    1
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
}
