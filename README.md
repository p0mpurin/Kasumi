<p align="center">
  <img src="docs/assets/readme-header.webp" alt="Kasumi: your PC and console games, streamed to a New 3DS" width="100%">
</p>

<p align="center">
  <b>Play GeForce NOW, Xbox and your own PC's Steam games on the New Nintendo 3DS.</b><br>
  A free, unofficial homebrew app. Also on PS Vita, as an early release.
</p>

<p align="center">
  <a href="https://github.com/p0mpurin/Kasumi/releases"><img alt="Latest release" src="https://img.shields.io/github/v/release/p0mpurin/Kasumi?label=release&color=7EBEA5&style=flat-square"></a>
  <a href="https://github.com/p0mpurin/Kasumi/releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/p0mpurin/Kasumi/total?color=7EBEA5&style=flat-square"></a>
  <img alt="Platform" src="https://img.shields.io/badge/platform-New%203DS%20%7C%20New%202DS%20XL%20%7C%20PS%20Vita-7EBEA5?style=flat-square">
  <a href="LICENSE"><img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-7EBEA5?style=flat-square"></a>
  <a href="https://discord.gg/K9Jy3t7YHE"><img alt="Discord" src="https://img.shields.io/badge/discord-join%20the%20chat-7EBEA5?style=flat-square&logo=discord&logoColor=white"></a>
  <a href="https://ko-fi.com/p0mpurin"><img alt="Support on Ko-fi" src="https://img.shields.io/badge/ko--fi-support%20Kasumi-7EBEA5?style=flat-square&logo=ko-fi&logoColor=white"></a>
</p>

<p align="center">
  <a href="https://github.com/p0mpurin/Kasumi/releases/latest"><b>Download</b></a> ·
  <a href="#install">Install</a> ·
  <a href="#getting-started">Getting started</a> ·
  <a href="docs/CONTROLS.md">Controls</a> ·
  <a href="docs/FAQ.md">FAQ</a> ·
  <a href="https://discord.gg/K9Jy3t7YHE">Discord</a>
</p>

---

## Three ways to play

<table>
  <tr>
    <td width="33%" valign="top">
      <img src="docs/assets/service-geforce-now.webp" width="100%" alt="GeForce NOW: PC games from NVIDIA's servers"><br>
      Your Steam, Epic and other PC games, running on NVIDIA's servers.
      <b>No PC needed</b>, and the free tier works.
    </td>
    <td width="33%" valign="top">
      <img src="docs/assets/service-xbox.webp" width="100%" alt="Xbox: Game Pass, or your own console"><br>
      Game Pass and free-to-play games from the cloud <i>(beta)</i>, or
      <b>Remote Play from your own Xbox</b> <i>(new)</i>, no Game Pass needed.
    </td>
    <td width="33%" valign="top">
      <img src="docs/assets/service-steam-link.webp" width="100%" alt="Steam Link: games from your own PC"><br>
      Anything Steam on <b>your own PC</b> can run, over your home Wi-Fi. Pair
      once with a code, nothing else to install.
    </td>
  </tr>
</table>

<p align="center">
  <img src="docs/assets/how-it-works.webp" width="100%" alt="The games run on NVIDIA's servers, Microsoft's servers, your Xbox or your PC. Video and sound go to the 3DS, and your buttons go back.">
</p>

**Kasumi** (霞) means "mist". It is not affiliated with NVIDIA, Microsoft,
Valve, Nintendo or the OpenNOW project.

<p align="center">
  <a href="https://www.youtube.com/watch?v=mM7W9iZ7E_Q"><img src="https://img.youtube.com/vi/mM7W9iZ7E_Q/hqdefault.jpg" width="480" alt="Kasumi showcase video: GeForce NOW on the New 3DS"></a><br>
  <sub>▶ Watch the showcase on YouTube</sub>
</p>

## Features

<table>
  <tr>
    <td align="center" width="33%" valign="top">
      <img src="docs/assets/tile-controls.webp" width="100%" alt=""><br>
      <b>Plays like a controller</b><br>
      PlayStation-style layout, touch L3 / R3 / PS, gyro aiming, and custom
      button mapping per game.
    </td>
    <td align="center" width="33%" valign="top">
      <img src="docs/assets/tile-zoom.webp" width="100%" alt=""><br>
      <b>Readable on a small screen</b><br>
      The top screen's 800-pixel mode, zoom zones saved per game, and a
      magnifier on the lower screen.
    </td>
    <td align="center" width="33%" valign="top">
      <img src="docs/assets/tile-connection.webp" width="100%" alt=""><br>
      <b>Tuned for 3DS Wi-Fi</b><br>
      Hardware video decoding, smooth frame pacing, and a connection check that
      suggests a bitrate.
    </td>
  </tr>
</table>

**Your games**
- A shelf of covers with All, Favourites and Recent tabs, saved on the SD card
  so it opens instantly. *Continue* restarts your last game in one press.
- Bitrate, gyro, layout and button mapping can be set for one game only.

**While you play**
- Hold START + SELECT for screenshots, zoom, gyro, sound and disconnect.
- A remote keyboard and touchpad for launchers, sign-in screens and chat, and
  voice chat through the console's microphone.
- Closed the lid or lost Wi-Fi? Kasumi reconnects to the same game.

**GeForce NOW**
- Shows your place in the queue with a wait estimate. Close the lid while you
  wait: a chime and the notification light tell you when it's ready.
- Picks the fastest server for your Wi-Fi, and works with GeForce NOW Alliance
  partners in countries where they run the service.

**Xbox**
- In the Xbox library, press Y to see your own consoles. One in standby wakes
  up by itself. Turn on **Settings > Devices & connections > Remote features**
  on the Xbox first. Away from home, its router needs UPnP or UDP port 9002
  forwarded. Remote Play was written by [lucahttp](https://github.com/lucahttp).

**Steam Link**
- Play Big Picture, your desktop, recent games and non-Steam games. Up to four
  PCs can be paired.
- For point-and-click games, the lower screen can show the game so you tap
  where to click.

**The app itself**
- Eleven colour themes, a short first-run tour, and updates installed from
  inside Kasumi with the release notes on screen.

## Screenshots

<table>
  <tr>
    <td align="center"><img src="docs/screenshots/hub.png" width="260" alt="The game hub with the Steam Link card"><br>The game hub</td>
    <td align="center"><img src="docs/screenshots/shelf.png" width="260" alt="Steam games on the cover shelf"><br>Your games on a shelf</td>
    <td align="center"><img src="docs/screenshots/game-page.png" width="260" alt="A game's page"><br>A game's page</td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/in-game.png" width="260" alt="Genshin Impact streaming with stats"><br>Playing, with live stats</td>
    <td align="center"><img src="docs/screenshots/stream-menu.png" width="260" alt="Stream menu"><br>Stream menu</td>
    <td align="center"><img src="docs/screenshots/zoom-zone.png" width="260" alt="Zoom zone"><br>Zoom zones for small text</td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/settings.png" width="260" alt="Settings"><br>Settings</td>
    <td align="center"><img src="docs/screenshots/keyboard.png" width="260" alt="Remote keyboard"><br>Remote keyboard</td>
    <td align="center"><img src="docs/screenshots/queue.png" width="260" alt="Waiting in the queue"><br>Waiting in the queue</td>
  </tr>
</table>

## Requirements

- A **New** Nintendo 3DS, New 3DS XL or New 2DS XL (the original 3DS lacks the
  video decoder).
- Custom firmware ([Luma3DS](https://3ds.hacks.guide/)) to install homebrew.
- At least one of:
  - a **GeForce NOW** account, from NVIDIA or a GeForce NOW Alliance partner
    (the free tier works, with a queue and one-hour sessions);
  - a **Microsoft account** for Xbox Cloud Gaming (most games need Game Pass
    Ultimate; free-to-play games like Fortnite don't), or for Remote Play from
    your own Xbox (no Game Pass needed);
  - a **Windows, Mac or Linux PC running Steam** on the same Wi-Fi, for Steam
    Link (Remote Play on, in Steam's settings).
- 2.4 GHz Wi-Fi with a good signal (3 bars is best).

**PS Vita (early release):** any PS Vita or PS TV with HENkaku/Ensō. The same
accounts work. The Vita build is new and still being tested: see below.

## Install

<img src="docs/assets/install-qr.png" width="160" align="right" alt="QR code for Kasumi.cia">

**Quickest:** open **FBI** on the 3DS, choose **Remote Install > Scan QR
Code**, and scan the code on the right. FBI downloads and installs the
latest Kasumi.cia directly.

Or download `Kasumi.cia` from the
[Releases](https://github.com/p0mpurin/Kasumi/releases) page and install it
with FBI, or copy `Kasumi.3dsx` to `sdmc:/3ds/` and start it from the
Homebrew Launcher.

After that, Kasumi updates itself: **Settings > Updates** shows what's new
and installs the latest release in place (it checks automatically, only in
the menus). Your login, library and settings are kept. Every download is
checked against the release's SHA256SUMS before anything is installed.

**PS Vita (early release):** install `Kasumi.vpk` from the Releases page with
VitaShell. It's still being tested: if something doesn't work, send a report
code from Settings. Kasumi keeps its files in `ux0:data/kasumi`. The game fills the
screen; open the stream menu to see the controls panel. The rear touchpad's
corners are L2 / R2 (top) and L3 / R3 (bottom). For now updates are
downloaded to `ux0:data/kasumi/Kasumi.vpk` for you to install with
VitaShell, and HOME Menu shortcuts and the HOME Menu theme are 3DS-only.

## Getting started

1. Open Kasumi and follow the short tour: it sets your language, Japanese
   labels, button layout and button names. Then pick a service on the hub. Only
   the service you pick asks you to sign in.
2. Press **A** on its card to set it up. No password is ever typed on the 3DS:
   - **GeForce NOW** and **Xbox**: open the web address shown on your phone
     or computer and enter the code. Most GeForce NOW accounts are NVIDIA's
     (the default); if you bought it from a local partner, first pick it in
     **Settings > Account > GeForce NOW provider**.
   - **Steam Link**: start Steam on your PC. Kasumi finds it on your Wi-Fi and
     shows a code; type it into the window Steam opens on the PC. If it isn't
     found, press **X** and type the PC's address instead.
3. Your games appear on the shelf. Press **A** on one to open it, then **A**
   again to play. **B** goes back to the hub, where the other services wait.
4. During play, hold **START + SELECT** for the stream menu. Every button is listed in
   [Controls and tips](docs/CONTROLS.md).

## FAQ

**Can you cloud game on a 3DS without a PC?**
Yes. With GeForce NOW or Xbox Cloud Gaming, a New 3DS streams straight from the
cloud. You only need the console, Wi-Fi and an account.

**Does it work on an original 3DS or 2DS, or in an emulator?**
No. Kasumi needs the hardware video decoder that only the "New" models have.

**Do I need to pay for GeForce NOW?**
No. The free tier works, with a queue before each session and a one-hour limit.

**How is the latency?**
In testing the network round trip was around 60-80 ms, plus one or two frames.
It suits adventure, RPG and most action games better than competitive shooters.

**Is my account safe?**
You sign in on NVIDIA's or Microsoft's own page, on your phone or PC, so Kasumi
never sees your password. It is still an unofficial client, so use it at your own
discretion.

**Something isn't working?** The [full FAQ](docs/FAQ.md) covers launch errors,
an empty library, PCs that aren't found, controller problems and more.

## Privacy

Kasumi only talks to the services you set up, GitHub for updates, and its own
report service if you allow it. Reports and performance stats are **opt-in**.

Never share `gfn-session.json`, `xcloud-login.json` or `steam-link.json` from
`sdmc:/3ds/kasumi/`: they let others use your accounts or stream from your PC.
The diagnostic logs leave logins out and are safe to attach to bug reports.

[Read exactly what is sent, stored and kept](docs/PRIVACY.md).

## Reporting problems

The easiest way: in Kasumi, open **Settings > System > Send diagnostic
report**, then mention the code it shows (like `K7F-2QX`) in your
[bug report](https://github.com/p0mpurin/Kasumi/issues/new?template=bug_report.yml)
or in the [Discord](https://discord.gg/K9Jy3t7YHE). Kasumi keeps the log of the
previous run too, so this works even after a crash or freeze.

You can also attach the files yourself: `sdmc:/3ds/kasumi/kasumi-diagnostic.txt`
(this run) and `kasumi-diagnostic-previous.txt` (the run before), plus, after a
crash, the newest Luma dump from `sdmc:/luma/dumps/arm11/`. Ideas are welcome
as [feature requests](https://github.com/p0mpurin/Kasumi/issues/new?template=feature_request.yml).

## Community

<p align="center">
  <a href="https://discord.gg/K9Jy3t7YHE"><img src="docs/assets/discord-qr.png" width="150" alt="QR code for the Kasumi Discord"></a><br>
  <b><a href="https://discord.gg/K9Jy3t7YHE">Join the Kasumi Discord</a></b><br>
  <sub>Chat with other players, get setup help, share reports and hear about new versions first.</sub>
</p>

The same code is in Kasumi under **Settings > System > Kasumi Discord**: scan it
with your phone straight from the 3DS.

## Support Kasumi

Kasumi is free and always will be. If it made your 3DS feel new again, you
can support its development on **[Ko-fi](https://ko-fi.com/p0mpurin)**.
20% of every donation goes to charity.

<p align="center">
  <a href="https://ko-fi.com/p0mpurin"><img alt="Support Kasumi on Ko-fi" src="https://img.shields.io/badge/ko--fi-support%20Kasumi-7EBEA5?style=for-the-badge&logo=ko-fi&logoColor=white"></a>
</p>

## Building

`make` builds the 3DS app with devkitPro, and `tools/build-vita.sh` the Vita one
with VitaSDK. See [Building Kasumi](docs/BUILDING.md) for the setup,
[how Kasumi works](docs/HOW-KASUMI-WORKS.md) for a tour, and the
[technical notes](docs/TECHNICAL.md) for the details.

## Credits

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

GeForce NOW and NVIDIA are trademarks of NVIDIA Corporation. Xbox and Xbox
Cloud Gaming are trademarks of Microsoft Corporation. Steam and Steam Link are
trademarks of Valve Corporation. Nintendo 3DS is a trademark of Nintendo.
Kasumi is an unofficial fan project and is not affiliated with or endorsed by
any of these companies.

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
