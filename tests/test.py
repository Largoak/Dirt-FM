from pathlib import Path
import math, tempfile, shutil, sys, subprocess, zipfile, tomllib
root=Path(__file__).resolve().parents[1]
build=root/"build"
sys.path.insert(0,str(build/"test-python"))
import numpy as np
import soundfile as sf

def run(*args,cwd=root):
    subprocess.run(list(map(str,args)),cwd=cwd,timeout=60,check=True)

with tempfile.TemporaryDirectory(dir=build,prefix='test-') as tmp:
    game=Path(tmp)
    (game/'fixture-only').touch()
    (game/'mods').mkdir()
    shutil.copyfile(root/'dist/cab_radio.zip',game/'mods/cab_radio.zip')
    run(build/'loader_test.exe',game)
    mod=game/'mods/.unpacked/cab_radio/mods/cab_radio'
    with zipfile.ZipFile(root/'dist/cab_radio.zip') as archive:
        for member in archive.namelist():
            assert (game/'mods/.unpacked/cab_radio'/member).read_bytes()==archive.read(member)
    for k in tomllib.loads((root/'mod/mod.toml').read_text())['setting']:
        assert f"{k['name']} = {k['default']}" in (game/'mod_configs/cab_radio.ini').read_text('utf-8-sig')
    (game/'bad.toml').write_text('[[station]]\nname = "Bad"')
    (game/'broken.mp3').write_bytes(b'bad-file')
    (game/'empty').mkdir()
    folder=game/'songs'
    folder.mkdir()
    for index,(ext,rate) in enumerate([('MP3',44100),('ogg',48000),('flac',32000),('wav',22050)]):
        samples=0.2*np.sin(np.arange(rate)*2*math.pi*(220+110*index)/rate)
        if index%2:samples=np.stack([samples,samples],axis=1)
        sf.write(folder/f"track {index+1} café.{ext}",samples,rate)
    (folder/'ignore.txt').write_text('no')
    run(build/'offline.exe',game)
    sim=game/'simulation'
    sim.mkdir()
    shutil.copyfile(mod/'stations.toml',sim/'stations.toml')
    shutil.copyfile(build/'recovery.exe',sim/'recovery.exe')
    run(sim/'recovery.exe',cwd=sim)
    user=game/'mod_configs/cab_radio'
    user.mkdir()
    shutil.copytree(folder,user/'custom_music')
    # Deliberately unreachable loopback primary in the TEMPORARY fixture only.
    # Force a real failure and exercise the live, configured backup.
    data=(mod/'stations.toml').read_text()
    first=tomllib.loads(data)['station'][0]['url']
    (user/'stations.toml').write_text(data.replace(first,'https://127.0.0.1:1/test-only'))
    shutil.copyfile(build/'host.exe',game/'host.exe')
    shutil.copyfile(build/'test_loader_stub.dll',game/'version.dll')
    run(game/'host.exe',mod,cwd=game)
print('All package and isolated SDK checks passed.')
