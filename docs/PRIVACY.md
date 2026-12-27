# Privacy

[Back to the README](../README.md)

**Who Kasumi talks to.** Only the services you set up: NVIDIA (sign-in, your
library, servers and game sessions), or your GeForce NOW partner if you picked
one; Microsoft (sign-in, Xbox Cloud Gaming sessions and the Game Pass catalog);
and, for Steam Link, your own PC on your home network, plus Steam's store for
the names and covers of games you played. Also GitHub, to check for and
download updates; and Kasumi's report service, only if you allow it (below).
When a cloud game starts, the stream also asks NVIDIA's and Google's public
STUN servers for your public address, as browsers do for video calls; nothing
else is sent to them.

**What stays on your SD card** (`sdmc:/3ds/kasumi/`):

- `gfn-session.json`, `xcloud-login.json` and `steam-link.json`: your
  GeForce NOW login, your Microsoft login and your PC pairings. **Never share
  these files.** No password is in them (you never type one on the 3DS), but
  they let anyone use those accounts or stream from your PC.
- Your settings, library cache, chosen provider, a random console ID made by
  Kasumi, and the diagnostic logs.
- The names of Wi-Fi networks you played on, with their fastest server and
  whether the last session there was choppy. They are used to pick the server
  and *Weak / hotspot* mode, and are never logged or sent anywhere.

The diagnostic logs (`kasumi-diagnostic.txt` and
`kasumi-diagnostic-previous.txt`) exclude tokens, passwords and anything you
type, and are safe to attach to bug reports.

**Sharing is opt-in.** Kasumi asks once, **"Help improve Kasumi?"**. If you
choose *Share*, it sends:

- **Problem reports**: the log, on its own when something goes wrong (the
  previous run crashed, froze or lost power, a game failed to launch, or the
  stream could not reconnect), at most once per run and never during a game.
- **Performance stats**: after each session of 30 seconds or more, a few
  numbers (session length, game, server, ping, bitrate, frame rate, lost and
  repeated frames, reconnects, decode time), and for each launch whether the
  game started and why not, the provider, queue time and how long it took.
  Each comes with Kasumi's version and the random install ID, so one
  console's numbers can be grouped. No log text, no account, no addresses.
  Kept 90 days.

If you choose *No thanks*, nothing is ever sent unless you use **Send
diagnostic report** yourself. Change either one anytime under Settings >
System (*Share problem reports*, *Share performance stats*); turning stats off
also deletes the ones not sent yet.

A report holds the logs of this run and the previous one, your
`settings.json` (including the random install ID, which is not linked to your
NVIDIA account), and the newest Luma crash dump of Kasumi from the last few
days. Public IP addresses in the logs are shortened to their first two
numbers, and your login is never included. Reports are kept for 30 days and
are only readable by the developer. The service doesn't store your IP
address: it only keeps a scrambled hourly counter to stop flooding, deleted
after an hour. The service's code is in
[`server/report-worker`](../server/report-worker).
