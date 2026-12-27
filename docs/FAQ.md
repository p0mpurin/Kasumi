# FAQ

[Back to the README](../README.md)

### Can you cloud game on a 3DS without a PC?

Yes. With Kasumi, a New 3DS streams games straight from GeForce NOW's cloud
servers. You don't need a gaming PC, only the 3DS, Wi-Fi and a GeForce NOW
account.

### How do I play Steam or other PC games on a 3DS?

Two ways. With **GeForce NOW**, link your Steam, Epic, Ubisoft or other store
account in GeForce NOW (on [play.geforcenow.com](https://play.geforcenow.com)
or its app), then launch the game from Kasumi; it runs on NVIDIA's servers
using the copy you own. With **Steam Link**, Kasumi streams the games from
your own PC instead: pair it once and play anything Steam on that PC can run.

### How is Kasumi different from Moonlight?

[Moonlight](https://github.com/zoeyjodon/moonlight-N3DS) streams from your
own PC through Sunshine or NVIDIA GameStream. Kasumi's Steam Link streams from
your own PC through Steam itself, with nothing else to install, and its other
two services need no PC at all.

### A game on my PC ignores the controller (Steam Link).

Some PC games only take keyboard and mouse, like Minecraft Java Edition. In
Steam on the PC, turn on Steam Input for that game and pick a keyboard and
mouse layout, or add a controller mod (Controlify, for Minecraft).

### The left stick only scrolls or zooms (Steam Link).

On the PC's desktop, Steam applies its desktop controls, where the left stick is
a scroll wheel. Start the game from Big Picture, or on the PC set **Steam >
Settings > Controller > Desktop layout** to Gamepad.

### Can I see the Japanese under the button names?

Since 1.3 Kasumi starts in English only. Turn the small Japanese lines on in
**Settings > System > Japanese labels**. The kanji artwork shows either way.

### Kasumi can't find my PC (Steam Link).

Some routers, guest networks and PC firewalls block the search. Press **X** on
the Steam Link card (or Y, then X, once paired) and type your PC's IPv4
address: run `ipconfig` on the PC and look for a number like 192.168.1.20. If
nothing answers there either, set the PC's network to *Private* in Windows'
network settings, or allow Steam through Windows Firewall. On Linux, open UDP
ports 27031-27036 and TCP ports 27036-27037 in the firewall (ufw, firewalld).

### Steam Link connects, but there is no picture.

Kasumi tries three times by itself, asking the PC for different video settings.
If none works: restart Steam, update the graphics driver, and turn hardware
encoding off in **Steam > Settings > Remote Play > Advanced Host Options**.
Still nothing? Send a report from **Settings > System**, and keep
`logs/streaming_log.txt` from the PC's Steam folder: it says why Steam's video
encoder stopped. "The PC didn't answer the stream connection" is different: the
PC was found but its stream port gave no answer, which is most often its firewall.

### Do I need a paid GeForce NOW membership?

No. The free tier works, with a queue before each session and a one-hour
limit. Kasumi shows the queue with a wait estimate and warns you before the
hour ends.

### Does it work on an original 3DS or 2DS?

No. Kasumi decodes video with the hardware decoder that only the "New"
models have.

### 30 or 60 FPS, and which bitrate?

GeForce NOW and Steam Link stream at 30 FPS by default; *Settings > Picture >
Frame rate* offers 60 FPS (beta), which wants strong Wi-Fi. Xbox Cloud Gaming
shows a steady 30 FPS of Xbox's 60. For GeForce NOW, Kasumi uses about 1.3 Mbps by default
(*Adaptive*), about 1.8-2 Mbps with *Sharp* on strong Wi-Fi, and about 1 Mbps
with *Steady 1 Mbps* for weak Wi-Fi or a phone hotspot.

### How is the latency?

It depends mostly on your distance to NVIDIA's servers and on your Wi-Fi. In
testing, the network round trip was around 60-80 ms, plus one or two frames
that Kasumi holds back to keep the picture smooth. It feels fine for
adventure, RPG and most action games, less so for competitive shooters. The
stream stats show your live ping.

### Is my account safe? Should I link Steam?

Kasumi signs in through NVIDIA's and Microsoft's own device-code pages on your
phone or PC and never sees those passwords. It never sees your Steam password
either: store accounts are linked inside GeForce NOW itself, and Steam Link
pairs with your PC through the code you approve in Steam, the same way Valve's
own Steam Link app does. The code is open source, so anyone can check what it
does. It is an unofficial client, so, as with any third-party client, use it
at your own discretion.

### My game save is gone. Did Kasumi delete it?

No. Kasumi never touches saves: they are kept by the game's store (Steam
Cloud, Epic, Ubisoft...) or the game's own account. Leaving the stream closes
the game at once, so **quit from the game's own menu first** to let it save
and sync. Also check you launched the same store's version as before.

### GeForce NOW in my country is sold by a local partner. Does it work?

Yes (still new). In some countries GeForce NOW is run by a GeForce NOW
Alliance partner with its own accounts and servers. Open **Settings > Account
> GeForce NOW provider**, pick your partner, sign out if you were signed in,
and sign in again; your library, servers and sessions then go through that
partner. The list comes from NVIDIA, and players have confirmed it works with
ABYA and Digevo (Chile) and Pentanet (Australia). Keep *NVIDIA* if your
account is NVIDIA's own, even when a partner exists in your country. Partner
queues can be much longer than NVIDIA's.

### "This account can't stream here" or an empty library?

Usually the account and the provider don't match: an NVIDIA account signed in
through a partner, or a partner account signed in through NVIDIA. Change
**Settings > Account > GeForce NOW provider**, sign out and sign in again.

### "Launch failed" or a countdown before my game starts?

- **Session limit (HTTP 403)**: NVIDIA still counts an earlier session (it
  can take a few minutes to release one), or GeForce NOW is open on another
  device. If a game is running elsewhere, Kasumi offers to resume it here or
  end it; otherwise it counts down and tries again by itself. Closing
  GeForce NOW on your other devices and browser tabs helps.
- **Too many requests (HTTP 429)**: NVIDIA limits launch attempts after
  several in a row. Kasumi waits it out and tries again by itself; pressing
  launch over and over makes it last longer.
- **"Limited mode" (HTTP 500)**: NVIDIA has restricted streaming on the
  account itself. Check whether it can play on
  [play.geforcenow.com](https://play.geforcenow.com); if not, the account needs
  sorting out with NVIDIA.

### Kasumi asked me to sign in again. Why?

Your login is renewed in the background. If NVIDIA can't be reached at that
moment (no Wi-Fi yet, a busy server), Kasumi keeps your login and just asks
you to try again; you only need to sign in again when NVIDIA no longer
accepts the old login.

### Does it run on an emulator (Citra / Azahar)?

No. Kasumi needs the New 3DS hardware video decoder and a real network
connection.

### What happens when I close the lid mid-game?

The 3DS turns Wi-Fi off when the lid closes, so the stream stops. Kasumi keeps
your game on the rig and reconnects on its own when you open the lid again.

### Which games work?

Any game in your GeForce NOW or Xbox Cloud Gaming library, and anything Steam
on your PC can run. Kasumi shows up as a standard
controller, so games with controller support work out of the box, and Steam
games work too even without native controller support, because Steam Input
translates the controller for them. The touchpad and keyboard are for
navigating launchers, sign-in screens and chat, not for playing.
