"""Build-time downloads only. Neither Python nor Git is used by the game."""
from pathlib import Path
import hashlib, subprocess, urllib.request
sdk=Path("build/loader")
if not sdk.exists():
    subprocess.run(["git","clone","--depth","1","--branch","v4.0.0","https://github.com/veilednet/DirtTownModLoader.git",str(sdk)],check=True)
if subprocess.check_output(["git","-C",str(sdk),"rev-parse","HEAD"],text=True).strip()!="c758b44975373f9251735e2731de7c06fefe416d":
    raise SystemExit("Expected the pinned Loader 4.0.0 checkout")
subprocess.run(["git","-C",str(sdk),"diff","--quiet","HEAD","--","sdk/modloader.h"],check=True)
base="https://raw.githubusercontent.com/"
ma=base+"mackron/miniaudio/877ea4a7c2601c7b0f2a44e83dfac42e6470fea6/"
stb=base+"nothings/stb/21866938dc8288aec83f31bb02e655a0d3847cd7/"
toml=base+"marzer/tomlplusplus/v3.4.0/"
for name,url,digest in [
 ("miniaudio.h",ma+"miniaudio.h","6B376C7FBB1352BA1E0E432AB66069B335EA9405E45CB6C30B97EF0F3C9C3E0E"),
 ("miniaudio-LICENSE.txt",ma+"LICENSE","457F1B500E0ADF6BC059EDDDFA78A2F62012E7C3BB43476C20E0BD23B25BA0EB"),
 ("stb_vorbis.c",stb+"stb_vorbis.c","97A8FEBC738E6A29FAFC8D8BC557C7F17AD3DB7BA6544485F59395CC6008B764"),
 ("stb-LICENSE.txt",stb+"LICENSE","EB36E45C704DD0B59730115523E089B051852625B4DB0A6FE76C991900AF20E7"),
 ("toml.hpp",toml+"toml.hpp","6B5172AD4DD6519AEC67B919181FA7A38A2234131E5B2AFA232DFE444819783E"),
 ("toml-LICENSE.txt",toml+"LICENSE","529BC3900A9571E49DB285B0DF432397E70B881CC3BF48DE6667AE74FF4B06D8")]:
    dest=Path("build/audio")/name
    dest.parent.mkdir(parents=True,exist_ok=True)
    data=dest.read_bytes() if dest.exists() else urllib.request.urlopen(url,timeout=45).read()
    if hashlib.sha256(data).hexdigest().upper()!=digest: raise SystemExit("Source hash mismatch: "+name)
    if not dest.exists(): dest.write_bytes(data)
