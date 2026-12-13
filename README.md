# Dirt FM

**Live radio and your own music in Dirt Town** · Windows x64 · By Largo

[**Download cab_radio.zip**](https://github.com/Largoak/Dirt-FM/releases/latest/download/cab_radio.zip) · [Release notes](https://github.com/Largoak/Dirt-FM/releases) · [Changelog](CHANGELOG.md) · [Roadmap](ROADMAP.md) · [Report a problem](https://github.com/Largoak/Dirt-FM/issues)

Climb into a truck or machine and the radio fades in. Step out and it goes quiet. When you switch vehicles, your station, volume and on/off choice follow you for the rest of the session. The in-game card briefly shows the station, song title when available, volume and your current keys.

## Install

1. Close Dirt Town and install [Dirt Town Mod Loader 4.0.0](https://github.com/veilednet/DirtTownModLoader/releases/tag/v4.0.0) on a supported game build. This is a native DLL mod for SDK v5.
2. Place **[cab_radio.zip](https://github.com/Largoak/Dirt-FM/releases/latest/download/cab_radio.zip)** in the Steam game's `Dirt Town\mods\` folder. Leave it zipped. Keep one copy. GitHub's source archives are for building the mod yourself.
3. Start Dirt Town and enter a vehicle on a site. Country starts at 35% by default. To start offline, set `start_station = 6` in `mod_configs\cab_radio.ini` before loading a site.

## Controls

| Key | In the cab |
| --- | --- |
| **5** | Turn the radio off or back on |
| **4** / **6** | Previous / next station, wrapping around |
| **[** / **]** | Lower / raise the volume by 5 percentage points |

**If 4 changes your machine's speed range**, set `previous_station = 9` in `mod_configs\cab_radio.ini`. All five keys are editable. The card updates to show the new bindings.

## What's playing

| Preset | Station | Primary broadcast |
| --- | --- | --- |
| 1 | Country | Kickin' Country |
| 2 | Classic Rock | The Eagle |
| 3 | Pop | Power 181 |
| 4 | Rap / Hip-Hop | The Beat |
| 5 | Reggae | Reggae Roots |
| 6 | Custom Music | Shuffled local files |

Each live station has a backup stream. Press **4** once from Country to reach Custom Music. Drop **MP3, WAV, Ogg Vorbis or FLAC** files directly into `Dirt Town\mod_configs\cab_radio\custom_music\`, then switch away and back. A paused local song picks up where you left it. Live stations rejoin the current broadcast.

## Set your defaults

The loader creates `Dirt Town\mod_configs\cab_radio.ini` on launch. Change the values there to start on a different station, wait for a keypress before playing, or keep listening on foot.

```ini
toggle_radio = 5
previous_station = 4
next_station = 6
volume_down = [
volume_up = ]
default_volume = 35
play_outside_cab = false
hud_seconds = 4
start_enabled = true
start_station = 1
```

Use `hud_seconds = 0` to hide the card. Restart the game after changing startup settings. See the [player guide](mod/README.txt) for editing streams, troubleshooting and removal.

## Privacy and availability

Tuning a live station connects your PC to that broadcaster over HTTPS. It can see your IP address. Availability, language, ads and track information vary by stream. Dirt FM only requests entries from [stations.toml](mod/stations.toml) or your own replacement file. It has no analytics or updater. Your local music stays on your PC.

[Build from source](BUILD.md) · [Send feedback](https://github.com/Largoak/Dirt-FM/issues/new)

Built using veilednet's Mod Loader SDK, miniaudio, stb_vorbis and toml++. Third-party notices are included with the download.
