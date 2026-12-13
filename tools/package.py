from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
import hashlib, tomllib, re
root = Path(__file__).resolve().parents[1]
src = root/"mod"
build = root/"build"
output = root/"output"
spec = tomllib.loads((src/"mod.toml").read_text("utf-8"))
assert spec["loader"]=="4.0" and spec["events"]==["tick","frame"] and spec["enabled"]
assert set(spec)=={"name","author","version","description","enabled","events","loader","needs","setting"}
assert spec["needs"]==["cab_radio.dll","stations.toml"]
expected={"toggle_radio":"8","previous_station":"7","next_station":"9",
          "volume_down":"[","volume_up":"]","default_volume":"35","play_outside_cab":"false",
          "hud_seconds":"4","start_enabled":"true","start_station":"1"}
assert len(spec["setting"])==len(expected)
assert all(set(row)=={"name","default","help"} for row in spec["setting"])
assert {r["name"]:r["default"] for r in spec["setting"]}==expected
stations=tomllib.loads((src/"stations.toml").read_text("utf-8"))["station"]
assert len(stations)==6 and stations[-1]=={"name":"Custom Music","local":True}
urls={s[k] for s in stations[:5] for k in ("url","fallback")}
assert len(urls)==10 and all(u.startswith("https://") for u in urls)
dll=build/"cab_radio.dll"
data=dll.read_bytes()
pe=int.from_bytes(data[60:64],"little")
assert data[:2]==b"MZ" and data[pe:pe+6]==b"PE\0\0\x64\x86"
assert all(v in data for v in [b"MLUnload",b"ModLoaderApi",f"Dirt FM {spec['version']} ready".encode(),b"stations.toml"])
assert not any(u.encode() in data for u in urls)
# Optimizers inline the literal protocol comparison into an instruction.
# Check for actual authorities, including UTF-16LE, and audit all plugin sources.
for blob in (data,data[::2],data[1::2]):
    assert not re.search(rb'https?://[A-Za-z0-9-]+[.:/]',blob)
for unit in (root/"src").glob("*"):
    assert not re.search(rb'https?://[A-Za-z0-9]',unit.read_bytes())
assert "WinHttpOpen" in (root/"src/network.cpp").read_text()
assert not re.search(rb'(?i)[A-Z]:\\Users\\',data)
imports=set(re.findall(r"(?im)^\s*([\w.-]+\.dll)\s*$",(build/"imports.txt").read_text(errors="replace").lower()))
assert 'winhttp.dll' in imports and imports <= {'kernel32.dll','winhttp.dll','user32.dll','ole32.dll','advapi32.dll','shell32.dll','winmm.dll','ntdll.dll'},imports
exports=re.findall(r"(?im)^\s*\d+\s+[A-F0-9]+\s+[A-F0-9]+\s+(\w+)",(build/"exports.txt").read_text(errors="replace"))
assert exports==["MLUnload"],exports
files={"mod.toml":src/"mod.toml","stations.toml":src/"stations.toml","cab_radio.dll":dll,
       "README.txt":src/"README.txt","custom_music/README.txt":src/"custom_music/README.txt",
       "docs/Loader-LICENSE.txt":build/"loader/LICENSE"}
for dep in ["stb","miniaudio","toml"]:
    files["docs/"+dep+"-LICENSE.txt"]=build/"audio"/(dep+"-LICENSE.txt")
archive=root/"dist/cab_radio.zip"
archive.parent.mkdir(exist_ok=True)
prefix="mods/cab_radio/"
with ZipFile(archive,"w") as z:
    for name,path in files.items():
        out=output/prefix/name
        out.parent.mkdir(parents=True,exist_ok=True)
        out.write_bytes(path.read_bytes())
        z.writestr(ZipInfo(prefix+name,(2026,12,13,0,0,0)),out.read_bytes(),ZIP_DEFLATED)
with ZipFile(archive) as z:
    assert z.testzip() is None and z.namelist()==[prefix+k for k in files]
    for name,path in files.items():assert z.read(prefix+name)==path.read_bytes()
digest=hashlib.sha256(archive.read_bytes()).hexdigest()
archive.with_suffix(".zip.sha256").write_text(digest+"  cab_radio.zip\n",encoding="ascii")
print("Verified DLL imports:",sorted(imports),"exports:",exports)
print(archive.name,archive.stat().st_size,digest)
