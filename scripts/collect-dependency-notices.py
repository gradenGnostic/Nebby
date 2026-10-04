#!/usr/bin/env python3
"""Collect existing distro notices; unresolved matches remain release blockers."""
import pathlib, shutil, subprocess, sys, json
root=pathlib.Path(sys.argv[1]).resolve()
donor=pathlib.Path(sys.argv[2]).resolve()
out=root/"licenses"/"desktop-dependencies"
out.mkdir(parents=True,exist_ok=True)
records=[]
for library in sorted((root/"lib").iterdir()):
    candidates=[]
    for directory in (pathlib.Path("/lib/x86_64-linux-gnu"),pathlib.Path("/usr/lib/x86_64-linux-gnu"),pathlib.Path("/usr/lib/x86_64-linux-gnu/pulseaudio")):
        path=directory/library.name
        if path.exists():
            query=subprocess.run(["dpkg-query","-S",str(path.resolve())],capture_output=True,text=True)
            for line in query.stdout.splitlines():
                package=line.split(": ",1)[0].split(":",1)[0]
                notice=pathlib.Path("/usr/share/doc")/package/"copyright"
                if notice.is_file():candidates.append((package,notice))
    prefix=donor/"static-recomp-work/native-renderer/deps/usr/share/doc"
    if not candidates and prefix.is_dir():
        # Explicit donor dependency names only, never guess license ownership.
        stems={"libzip.so.4":"libzip4","libtinyxml2.so.10":"libtinyxml2-10","libspdlog.so.1.12":"libspdlog1.12","libfmt.so.9":"libfmt9","libshaderc.so.1":"libshaderc1"}
        package=stems.get(library.name)
        if package and (prefix/package/"copyright").is_file():candidates.append((package,prefix/package/"copyright"))
    packages=[]
    for package,notice in candidates:
        target=out/package
        target.mkdir(exist_ok=True)
        shutil.copy2(notice,target/"copyright")
        packages.append(package)
    records.append({"library":library.name,"notice_packages":sorted(set(packages))})
(out/"inventory.json").write_text(json.dumps(records,indent=2)+"\n")
missing=[r["library"] for r in records if not r["notice_packages"]]
print(f"Dependency notices: matched={len(records)-len(missing)} unresolved={len(missing)}")
if missing:print("Unresolved: "+", ".join(missing))
