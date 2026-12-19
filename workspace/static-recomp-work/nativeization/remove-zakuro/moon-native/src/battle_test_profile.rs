// A Battle Test session never opens the normal profile for writes. Keep the
// private copy after exit for inspection; never merge it back automatically.
use std::{fs, io, path::{Path, PathBuf}, time::{SystemTime, UNIX_EPOCH}};

fn copy_tree(source: &Path, target: &Path, depth: usize, files: &mut usize, bytes: &mut u64) -> io::Result<()> {
    if depth > 32 { return Err(io::Error::other("test profile nesting exceeds limit")); }
    for entry in fs::read_dir(source)? {
        let entry = entry?;
        let kind = entry.file_type()?;
        let destination = target.join(entry.file_name());
        if kind.is_symlink() || (!kind.is_file() && !kind.is_dir()) {
            return Err(io::Error::other("test profile must not contain symlinks or special files"));
        }
        if kind.is_dir() {
            fs::create_dir(&destination)?;
            copy_tree(&entry.path(), &destination, depth + 1, files, bytes)?;
        } else {
            *files += 1;
            *bytes = bytes.checked_add(entry.metadata()?.len()).ok_or_else(|| io::Error::other("profile size overflow"))?;
            if *files > 50000 || *bytes > 1024 * 1024 * 1024 {
                return Err(io::Error::other("test profile exceeds 50000 files / 1 GiB limit"));
            }
            // Copy contents, never hardlink save files back to the real profile.
            fs::copy(entry.path(), destination)?;
        }
    }
    Ok(())
}
pub fn create(source: &Path, parent: &Path) -> io::Result<PathBuf> {
    let source = source.canonicalize()?;
    if !source.is_dir() { return Err(io::Error::other("normal profile is not a directory")); }
    let parent = parent.canonicalize()?;
    if parent.starts_with(&source) { return Err(io::Error::other("test sandbox cannot be inside the source profile")); }
    let stamp = SystemTime::now().duration_since(UNIX_EPOCH).map_err(io::Error::other)?.as_nanos();
    let destination = parent.join(format!("nebby-battle-test-{}-{stamp}", std::process::id()));
    fs::create_dir(&destination)?;
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        fs::set_permissions(&destination,fs::Permissions::from_mode(0o700))?;
    }
    // On failure leave the partial copy for inspection, but abort the launch.
    // No fallback to opening the original profile is permitted.
    copy_tree(&source, &destination, 0, &mut 0, &mut 0)?;
    Ok(destination)
}

#[cfg(test)]
mod tests {
    use super::*;
    fn fixture() -> PathBuf {
        let stamp = SystemTime::now().duration_since(UNIX_EPOCH).unwrap().as_nanos();
        let root = std::env::temp_dir().join(format!("nebby-profile-fixture-{}-{stamp}", std::process::id()));
        fs::create_dir(&root).unwrap();root
    }
    #[test]
    fn copies_are_private_and_no_source_writes_occur() {
        let root=fixture();let source=root.join("normal");fs::create_dir_all(source.join("savedata/title")).unwrap();
        let original=source.join("savedata/title/main");fs::write(&original,b"normal-save").unwrap();
        let first=create(&source,&root).unwrap();let second=create(&source,&root).unwrap();
        assert_ne!(first,second);assert_eq!(fs::read(first.join("savedata/title/main")).unwrap(),b"normal-save");
        fs::write(first.join("savedata/title/main"),b"test-result").unwrap();
        assert_eq!(fs::read(&original).unwrap(),b"normal-save");
        assert_eq!(fs::read(second.join("savedata/title/main")).unwrap(),b"normal-save");
    }
    #[test]
    fn refuses_recursive_destination_or_missing_profile() {
        let root=fixture();assert!(create(&root,&root).is_err());
        assert!(create(&root.join("missing"),&root).is_err());
    }
    #[cfg(unix)]
    #[test]
    fn refuses_links_into_the_original_profile() {
        let root=fixture();let source=root.join("normal");fs::create_dir(&source).unwrap();
        fs::write(source.join("main"),b"original").unwrap();
        std::os::unix::fs::symlink(source.join("main"),source.join("linked-save")).unwrap();
        assert!(create(&source,&root).is_err());assert_eq!(fs::read(source.join("main")).unwrap(),b"original");
    }
}
