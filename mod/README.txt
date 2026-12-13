DIRT FM 1.0.1  |  Dirt Town  |  Largo
Windows x64. Requires Dirt Town Mod Loader 4.0.0 on a recognized game build.
This mod uses native code, SDK v5 tick and frame events and the loader's paper HUD.

INSTALL
1. Close Dirt Town. Install the official 4.0.0 loader first.
   https://github.com/veilednet/DirtTownModLoader/releases/tag/v4.0.0
2. Put cab_radio.zip, still zipped, in the Steam game's mods folder next to
   dirttown.exe. Keep only one copy. Restart the game after changing the package.
3. Load a site and get into a machine. Country fades in on first entry.
   Press 8 to turn it off. The choice persists when moving between machines.
   For no automatic streaming, see OFFLINE USE below before entering a site.

KEYS
  7        Previous station
  8        Radio on / off
  9        Next station
  [ or ]   Lower / raise by 5 percentage points

The paper card briefly shows the station, volume, assigned controls and the
song name when supplied. Stations can send ads, blank titles or delayed titles.
Live radio resumes at the current broadcast. Local playback pauses in place
on foot. Pausing the simulation for more than about two seconds silences
the radio. Volume keys change this session only. The radio does not change
game key bindings. All five shortcuts are editable. Stations wrap around.

UPGRADING FROM 1.0.0
The loader keeps your shortcuts when you replace the ZIP. To free up 4 for
vehicle speed, update these lines in mod_configs\cab_radio.ini and save.
  previous_station = 7
  toggle_radio = 8
  next_station = 9

STATIONS
  1  Country         Kickin' Country / SomaFM Boot Liquor
  2  Classic Rock    The Eagle / SomaFM Left Coast 70s
  3  Pop             Power 181 / SomaFM PopTron
  4  Rap / Hip-Hop   The Beat / Radio France Mouv'
  5  Reggae          Reggae Roots / FIP Reggae
  6  Custom Music    Your own files, shuffled without replacement per pass

Primary streams are from 181.FM. Each backup uses a different broadcaster.
Backup music or language may differ. Stations are third-party services and may
be offline, limited in your region or contain explicit lyrics. No music is
bundled, recorded or uploaded. The mod connects directly with WinHTTP over
HTTPS only to the selected URLs in stations.toml. This discloses your IP to
the selected broadcaster. No ads are removed. No telemetry or update service.
Ordinary Windows DNS and TLS verification apply. Play locally if you prefer.

CUSTOM MUSIC AND OFFLINE USE
After starting the game with the loader, find this folder in the game directory:
  mod_configs\cab_radio\custom_music\
Put MP3, WAV, Ogg Vorbis or FLAC files directly inside. File names are displayed
on the HUD. To refresh, tune away and back. With a loose mod installation the
custom_music folder beside cab_radio.dll also works. Do not save personal
files in mods\.unpacked. The loader can replace that cache after updates.

The loader creates mod_configs\cab_radio.ini. Set start_station = 6 before
loading a site for local music only. Stay on 6 to avoid network requests.
Set start_enabled = false to wait for 8 before playing. The start settings
are read on the first site tick. Restart to apply them again.
  default_volume = 35       0 to 100
  play_outside_cab = false  Set true to keep playing after stepping out.
  hud_seconds = 4           1 to 15, or 0 to hide popups
The five keys, volume, outside mode and card duration accept live edits.
If a setting is missing, let the loader add its default on startup.

CUSTOM STATIONS
For a persistent override, copy the packaged stations.toml to
mod_configs\cab_radio\stations.toml and edit that copy. Retain five stream
rows and one final local row. Each live row uses a name, a URL and a different
fallback. Use direct HTTPS MP3 responses, no redirects, playlists or logins.
Tune away and back to reload. Remove the override to return to defaults.

TROUBLESHOOTING AND REMOVAL
Check mods\modloader.log for "Dirt FM 1.0.1 ready". With an older loader,
upgrade the loader. If no audio device is found, connect an output device.
If the loader cannot write to the Steam folder, check folder access.
Close the game and remove cab_radio.zip to uninstall. Your music and config
files under mod_configs are left intact.

Credits: Dirt Town Mod Loader SDK by veilednet, miniaudio by David Reid,
stb_vorbis by Sean Barrett, toml++ by Mark Gillard. See docs for notices.
