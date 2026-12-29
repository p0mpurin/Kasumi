<p align="center">
  <img src="docs/assets/kasumi-blue.png" width="100%" alt="Kasumi for New 3DS and PS Vita">
</p>

<p align="center">
  <strong>Stream games from the cloud, your Xbox or your PC to your handheld.</strong><br>
  Free, open-source homebrew for the New Nintendo 3DS family, with an early release for PS Vita and PS TV.
</p>

<p align="center">
  <a href="https://github.com/p0mpurin/Kasumi/releases/latest"><img alt="Download the latest release" src="https://img.shields.io/github/v/release/p0mpurin/Kasumi?label=Download&amp;style=for-the-badge&amp;labelColor=0B1C38&amp;color=295A9A"></a>
  <a href="https://discord.gg/K9Jy3t7YHE"><img alt="Join the Kasumi Discord" src="https://img.shields.io/badge/Discord-Join-295A9A?style=for-the-badge&amp;labelColor=0B1C38&amp;logo=discord&amp;logoColor=white"></a>
</p>

<p align="center">
  <a href="#install">Install</a> &nbsp; · &nbsp;
  <a href="#getting-started">First launch</a> &nbsp; · &nbsp;
  <a href="docs/CONTROLS.md">Controls</a> &nbsp; · &nbsp;
  <a href="docs/FAQ.md">FAQ</a> &nbsp; · &nbsp;
  <a href="https://www.youtube.com/watch?v=mM7W9iZ7E_Q">Watch gameplay ↗</a>
</p>

## Three ways to play

| Service | Where your game runs | What you need |
| :--- | :--- | :--- |
| **GeForce NOW** | NVIDIA’s servers | An NVIDIA or Alliance partner account and a supported game. The free tier works. |
| **Xbox** | Xbox Cloud Gaming (beta) or your own Xbox | A Microsoft account. Most cloud games require Game Pass. Remote Play from your console works without it. |
| **Steam Link** | Your Windows, Mac or Linux PC | Steam running on your home network with Remote Play enabled. You can also stream non-Steam games and your desktop. |

## Install

<img src="docs/assets/install-qr.png" width="148" align="right" alt="Scan in FBI to install the latest Kasumi CIA on New 3DS">

**New 3DS · New 3DS XL · New 2DS XL**

With [Luma3DS](https://3ds.hacks.guide/) installed, open **FBI → Remote Install → Scan QR Code** and scan the code here to install Kasumi.

Prefer a file? Get [Kasumi.cia](https://github.com/p0mpurin/Kasumi/releases/latest/download/Kasumi.cia) for FBI, or put [Kasumi.3dsx](https://github.com/p0mpurin/Kasumi/releases/latest/download/Kasumi.3dsx) in `sdmc:/3ds/` and open it with the Homebrew Launcher.

The original 3DS, 3DS XL and 2DS lack the required hardware video decoder. For a stable stream, use a strong 2.4 GHz Wi-Fi connection.

<br clear="right">

**PS Vita · PS TV** &nbsp; <sub>EARLY RELEASE</sub>

On a system with HENkaku or Ensō, install `Kasumi.vpk` from [Releases](https://github.com/p0mpurin/Kasumi/releases) with VitaShell. Kasumi stores its files in `ux0:data/kasumi`.

<details>
<summary><b>Updates and platform differences</b></summary>

On 3DS, **Settings → Updates** shows release notes and installs updates in place. Kasumi checks automatically while you’re in the menus and verifies downloads against the release’s SHA256SUMS. Your login, library and settings carry over.

On Vita, install the downloaded `ux0:data/kasumi/Kasumi.vpk` with VitaShell. The game fills the screen. Open the stream menu to see the controls panel. The top corners of the rear touchpad act as L2 and R2, and the bottom corners act as L3 and R3. HOME Menu shortcuts and themes are exclusive to 3DS.

</details>

## Getting started

Follow the first-run tour to choose your language and button layout. Pick a service on the hub and press **A** on 3DS. You only need to set up the service you use.

- **GeForce NOW** — If you use an Alliance partner, select it under **Settings → Account → GeForce NOW provider** first. On your phone or computer, visit the address Kasumi displays and enter the code.
- **Xbox** — Enter the code on Microsoft’s sign-in page using your phone or computer. For Remote Play, enable **Settings → Devices & connections → Remote features** on your Xbox, then press **Y** in Kasumi’s Xbox library to find your console.
- **Steam Link** — Start Steam on your PC and enter Kasumi’s pairing code in the window Steam opens. If discovery fails, press **X** and enter the PC’s address.

On 3DS, press **A** to open a game and **A** again to play. Press **B** to return to the hub. During a stream, hold **START + SELECT** for screenshots, zoom, gyro, audio and disconnect options.

## Screenshots

<p align="center">
  <a href="docs/screenshots/shelf.png"><img src="docs/screenshots/shelf.png" width="31%" alt="Steam library on the cover shelf"></a>
  &nbsp;
  <a href="docs/screenshots/in-game.png"><img src="docs/screenshots/in-game.png" width="31%" alt="Genshin Impact streaming with live stats"></a>
  &nbsp;
  <a href="docs/screenshots/stream-menu.png"><img src="docs/screenshots/stream-menu.png" width="31%" alt="Stream menu and touch controls"></a>
</p>

<details>
<summary>Explore the hub, game page, zoom, settings, keyboard and queue</summary>

<p align="center">
  <a href="docs/screenshots/hub.png"><img src="docs/screenshots/hub.png" width="31%" alt="Service hub"></a>
  <a href="docs/screenshots/game-page.png"><img src="docs/screenshots/game-page.png" width="31%" alt="Game details"></a>
  <a href="docs/screenshots/zoom-zone.png"><img src="docs/screenshots/zoom-zone.png" width="31%" alt="Saved zoom zone"></a>
</p>
<p align="center">
  <a href="docs/screenshots/settings.png"><img src="docs/screenshots/settings.png" width="31%" alt="Settings"></a>
  <a href="docs/screenshots/keyboard.png"><img src="docs/screenshots/keyboard.png" width="31%" alt="Remote keyboard"></a>
  <a href="docs/screenshots/queue.png"><img src="docs/screenshots/queue.png" width="31%" alt="GeForce NOW queue"></a>
</p>

</details>

## Features

**Make small text readable.** Use the 800-pixel top-screen mode, save zoom zones for each game or keep a magnifier on the lower screen. In Steam Link, you can mirror the game on the touch screen and tap where you want to click.

**Set up each game once.** Save button mappings, layout, gyro sensitivity and bitrate per game. Browse your cached covers in All, Favourites or Recent, or use **Continue** to reopen your last game. Kasumi also includes eleven colour themes.

**Use both screens.** The lower screen adds a touchpad, keyboard and extra controller buttons, including L3 and R3. Use gyro to aim and the built-in microphone for voice chat. See [Controls and tips](docs/CONTROLS.md) for the full layout.

**Keep your place.** GeForce NOW shows a queue estimate and can alert you with a chime and notification light while the lid is closed. Kasumi checks your connection, suggests a bitrate, picks a fast server and tries to reconnect if Wi-Fi drops.

## FAQ

<details>
<summary><b>Can I play without a gaming PC or a subscription?</b></summary>

GeForce NOW and Xbox Cloud Gaming stream directly to your handheld. GeForce NOW’s free tier has a queue and a one-hour session limit. Some Xbox cloud games, including Fortnite, work without Game Pass. You can also use Remote Play with your own Xbox.

</details>

<details>
<summary><b>How much delay should I expect?</b></summary>

In testing, network round trips took around 60–80 ms, plus one or two frames of additional delay. Adventure games and RPGs tend to feel better than competitive shooters. Kasumi uses hardware video decoding and frame pacing on 3DS. Emulators are unsupported.

</details>

<details>
<summary><b>Can I wake my Xbox or pair more than one PC?</b></summary>

Kasumi can wake an Xbox in standby. Away from home, the Xbox router needs UPnP or UDP port 9002 forwarded. Steam Link remembers up to four paired PCs and supports Big Picture, recent games and desktop streaming.

</details>

[Read the full FAQ](docs/FAQ.md) for launch errors, empty libraries, controller problems and connection help.

## Privacy

Sign in on NVIDIA’s or Microsoft’s own page using your phone or computer. Kasumi never needs your account password. Diagnostic reports and performance stats are opt-in. [Read the privacy guide](docs/PRIVACY.md) for details on storage, network requests and retention.

**Keep your login files private.** Never share `gfn-session.json`, `xcloud-login.json` or `steam-link.json` from `sdmc:/3ds/kasumi/`. They can grant access to your accounts or PC.

## Reporting problems

Open **Settings → System → Send diagnostic report** and include the code in a [bug report](https://github.com/p0mpurin/Kasumi/issues/new?template=bug_report.yml) or on [Discord](https://discord.gg/K9Jy3t7YHE). Kasumi keeps the previous run’s log, so you can do this after restarting from a crash or freeze.

<details>
<summary>Attach logs manually</summary>

On 3DS, attach `kasumi-diagnostic.txt` and `kasumi-diagnostic-previous.txt` from `sdmc:/3ds/kasumi/`. After a crash, include the newest Luma dump from `sdmc:/luma/dumps/arm11/`.

</details>

## Community

[Join the Discord](https://discord.gg/K9Jy3t7YHE) for setup help and release news, or [suggest a feature](https://github.com/p0mpurin/Kasumi/issues/new?template=feature_request.yml). You can also scan the [Discord QR code](docs/assets/discord-qr.png) from **Settings → System → Kasumi Discord**.

### Support Kasumi

Kasumi is free and always will be. You can [support development on Ko-fi](https://ko-fi.com/p0mpurin). **20% of every donation goes to charity.**

## Building

Build for 3DS with devkitPro and `make`, or for Vita with VitaSDK and `tools/build-vita.sh`. A Wii U version is in development: it builds and runs in the Cemu emulator, but hasn't been tried on a console yet, so there is no download.

[Build guide](docs/BUILDING.md) · [How Kasumi works](docs/HOW-KASUMI-WORKS.md) · [Technical notes](docs/TECHNICAL.md)

## Credits

<details>
<summary>Contributors, open-source projects, voice and music</summary>

Kasumi builds on the open-source OpenNOW family of GeForce NOW clients,
especially [OpenNOW-Switch](https://github.com/OpenCloudGaming/OpenNOW-Switch)
and OpenNOW-Vita, and on libpeer, libsrtp, usrsctp, mbedTLS, libcurl,
jansson, libopus, stb_image, citro2d and libctru. MVD and zoom work was
informed by [Moonlight-N3DS](https://github.com/zoeyjodon/moonlight-N3DS), and its
[moonlight-common-c](https://github.com/moonlight-stream/moonlight-common-c)
3DS socket code showed how to get the largest receive buffer the 3DS allows.
Voice chat's echo cancellation and microphone setup follow
[TriCord](https://github.com/2b-zipper/TriCord), the 3DS Discord client.
Steam Link was written from [ihslib](https://github.com/mariotaku/ihslib)
(with Simone Caronni's pairing key exchange),
[NSteamLink](https://github.com/kxn/nsteamlink) and
[SteamDatabase/Protobufs](https://github.com/SteamDatabase/Protobufs); Xbox
Cloud Gaming from UnknownSKL's [Greenlight](https://github.com/unknownskl/greenlight),
xbox-xcloud-player and xal-node. Xbox Remote Play was contributed by
[lucahttp](https://github.com/lucahttp), cross-checked against
[XStreaming](https://github.com/Geocld/XStreaming) and
[Better xCloud](https://github.com/redphx/better-xcloud). Details in [THIRD_PARTY.md](THIRD_PARTY.md).

Kasumi's voice is VOICEVOX:春日部つむぎ ([VOICEVOX](https://voicevox.hiroshiba.jp)).
The Home Menu jingle and sound effects are original, made with
[`tools/audio`](tools/audio). Menu music from [Pixabay](https://pixabay.com/music/)
under the Pixabay Content License: "Bossa Nova Cafe Morning Breeze" by Alex Morgan
(573876), "Bossa Nova Morning Music" by Andriih (599227) and "Bossa Nova or Lofi"
by TheBoysBeats (296432).

</details>

GeForce NOW and NVIDIA are trademarks of NVIDIA Corporation. Xbox and Xbox
Cloud Gaming are trademarks of Microsoft Corporation. Steam and Steam Link are
trademarks of Valve Corporation. Nintendo 3DS is a trademark of Nintendo.
Kasumi is an unofficial fan project and is not affiliated with or endorsed by
any of these companies or the OpenNOW project.

## License

Kasumi is free software under the [GNU General Public License v3.0](LICENSE):
you may use, study, share and modify it, and anything you distribute that is
based on it must stay under the GPL with its source available. Third-party
components keep their own licences; see [THIRD_PARTY.md](THIRD_PARTY.md).

**Additional permission under GNU GPL version 3 section 7:** if you modify
this program, or any covered work, by linking or combining it with OpenSSL
(or a modified version of that library), containing parts covered by the
terms of the OpenSSL or SSLeay licenses, the licensors of this program grant
you additional permission to convey the resulting work. Corresponding Source
for a non-source form of such a combination shall include the source code
for the parts of OpenSSL used as well as that of the covered work. (The PS
Vita build links OpenSSL 1.1.1 through libcurl.)
