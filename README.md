# Hubitat Control

Control your [Hubitat](https://hubitat.com) home from your wrist.

A Pebble watch app for lights, dimmers, speakers, locks, garage doors, shades and
sensors, talking to your hub through its built-in **Maker API** app — over your
home network, or through Hubitat's cloud relay when you are out.

No account, no third-party service, no bridge to install. Your hub and your phone
are the only things involved.

- [Features](#features)
- [Supported watches](#supported-watches)
- [What you need](#what-you-need)
- [Setting it up](#setting-it-up)
- [Using it](#using-it)
- [Readings on other watchfaces and apps](#readings-on-other-watchfaces-and-apps)
- [Settings](#settings)
- [Devices it understands](#devices-it-understands)
- [Security](#security)
- [Battery](#battery)
- [Troubleshooting](#troubleshooting)
- [How it works](#how-it-works)
- [Building from source](#building-from-source)
- [Licence and trademarks](#licence-and-trademarks)

---

## Features

- **Your devices as tiles.** Up to 16 on the home screen, four to a page, each with
  its icon and current state. One press switches a light.
- **Touch or buttons.** On Pebble Time 2 and Pebble Round 2, tap a tile to toggle it,
  hold it for its controls and swipe between pages. Every watch can do all of it with
  the buttons.
- **Two themes**, Hubitat and Generic, and you can change every tile colour in either.
- **Every other device on one list**, with its current state — `On - 75%`, `Locked`,
  `Closed`, `72°`.
- **A glance from the launcher.** The line under the app's name shows how things
  stood when you closed it, such as `3 on, 1 open at 8:41`.
- **Local or Cloud**, switchable from the watch itself — no digging through phone
  settings when you leave the house.
- **Fast.** Your tiles are kept on the watch, so they are on screen before the
  network is touched. Live states load in behind it.
- **Careful with your credentials.** The watch never holds your access token, and
  the app refuses to send it to a network that has not proven it is your own.
- **Readings elsewhere.** Watchfaces and apps that support Pebble plugins can show
  your devices' states, with your permission. They can only look, not control.
- **Careful with your battery.** The app never polls, and closes itself after a
  minute rather than sitting open on your wrist.

---

## Supported watches

Every Pebble ever made, including the new ones.

| Watch | Screen | |
| --- | --- | --- |
| Pebble Classic / Steel | 144×168 | black & white |
| Pebble Time / Time Steel | 144×168 | colour |
| Pebble Time Round | 180×180 round | colour |
| Pebble 2 | 144×168 | black & white |
| Pebble Time 2 | 200×228 | colour |
| Pebble 2 Duo | 144×168 | black & white |
| Pebble Round 2 | 260×260 round | colour |

---

## What you need

- A Hubitat Elevation hub on your network.
- A Pebble watch, paired to the Pebble phone app.
- Five minutes to turn on Maker API and paste two URLs.

---

## Setting it up

### 1. Expose your devices in Hubitat

1. In the hub's web interface, go to **Apps → Add Built-In App → Maker API**.
2. Under **Select Devices**, pick every device you want on the watch. Only these
   are ever visible to the app.
3. Turn on **Allow Access via Local IP Address**. If you want control while away
   from home, also turn on **Allow Access via Cloud**.
4. Click **Done**, then reopen the app. Near the bottom it lists example URLs.
   The two you want are both labelled *Get All Devices*:

   ```
   http://192.168.1.10/apps/api/34/devices?access_token=xxxxxxxx-xxxx-…
   https://cloud.aws.hubitat.com/api/<hub-id>/apps/34/devices?access_token=xxxxxxxx-xxxx-…
   ```

   Copy them on a computer if you can. In a phone browser the Maker API page may
   not copy the whole line, and does not scroll sideways to show you what is
   missing.

   Keep the IP address in the local URL. A name such as `hubitat`, `hubitat.lan` or
   `hubitat.home` works too, but Pebble treats it as an Internet address and asks
   you to approve it separately.

   Older cloud URLs start with `https://cloud.hubitat.com` instead. The app accepts
   both, but if yours has stopped working, copy the current one from this page.

### 2. Configure the watch app

Open the app's settings from the Pebble phone app and paste those two URLs into
**Local URL** and **Cloud URL**, exactly as the hub printed them. The address,
app id and access token are read out of them — there is nothing to assemble by
hand.

Then set **Cloud Access Available** to match whether you enabled *Allow Access via
Cloud* above, pick a starting **Control Mode**, and save. If you have no cloud
access, leave the Cloud URL blank and turn that setting off — the app will run
Local-only and say so.

### 3. Choose your tiles

Open Hubitat Control on the watch once, so that it can read your devices. Then open
its settings again and pick a device for each tile under **Tiles**. Leave tiles
empty if you like; a page with nothing on it is not shown.

> **Your access token is a password for every device you selected.** Anyone who
> has it can unlock what it can unlock. Treat the settings page like a password
> field, and see [Security](#security) for what the app does to protect it.

---

## Using it

### Tiles

| Buttons | Touch | What it does |
| --- | --- | --- |
| **Up / Down** | — | Move the highlight, and on to the next page |
| **Select** | Tap | Switch the device on or off |
| **Hold Select** | Hold | Open the device's own screen |
| **Hold Up / Down** | Swipe | Turn the page |
| **Back** | — | Leave the app |

On a touch watch the highlight stays hidden until you use a button, and the first
press only brings it into view.

A **lock or garage door** opens its own screen instead of acting, so unlocking is
always something you chose to do. See [Locks and doors](#locks-and-doors). A sensor
is read again, and a momentary button is pushed.

If the hub cannot be reached, the reason is shown on the tiles page.

### Menu

The last page, after your tiles. Hold **Up** on the first page to jump straight to it.
It always opens on **All Devices**, whichever way you came.

| Row | What it does |
| --- | --- |
| **All Devices** | Opens the full device list. The line below shows how many were found. |
| **Refresh Devices** | Re-reads the hub from scratch. Use after adding a device in Hubitat, or to retry after an error. |
| **Connection** | Switches **Local** ⇄ **Cloud**. Reads `Local only` when no cloud route is configured. |
| **Status** | What the link last did, or why it failed. Select re-reads all states. |

### Device list

| Button | Action |
| --- | --- |
| **Up / Down** | Move through the list |
| **Select** | Open the device |
| **Hold Select** | Toggle it **without opening it**, by the same rules as a tile |
| **Back** | Return to the menu |

### Device screen

| Button | Switch / Lock / Door | Dimmer / Volume / Shade | Sensor |
| --- | --- | --- | --- |
| **Select** | Toggle on ⇄ off | Toggle on ⇄ off | Re-read now |
| **Up** | Turn on / lock / open | Raise the level | — |
| **Down** | Turn off / unlock / close | Lower the level | — |

Holding up or down repeats. The level is sent once you stop moving it, so
dragging a dimmer from 10% to 80% is **one** command to your hub, not fourteen.

Momentary buttons fire on a single **Select**, with a short buzz to confirm.

Touch watches also have on-screen buttons for all of this. Hold **−** or **+** to
keep going, and swipe right to go back.

### It closes itself

After **a minute with no button or touch**, the app closes and hands the screen
back to your watchface. Any press starts the minute again — moving between tiles, opening a device, or coming back from one.

This is deliberate. A control app is something you use for a few seconds and walk
away from, and one left open on your wrist keeps the watch awake for no reason.
Readings arriving from your hub do not count as activity: the app closes because
*you* stopped using it, not because the hub went quiet.

The exception is the settings page. The Pebble app can only refresh or save while the
watch app is running, so it stays open for up to ten minutes while you are in the
settings, and goes back to a minute when you save. **Back** still closes it.

---

## Readings on other watchfaces and apps

Hubitat Control includes a **Pebble plugin**, so another watchface or app that
supports plugins can show whether a light is on, a door is locked or how warm a
room is. It needs Pebble phone app 2.0 or later, and there is nothing extra to
install.

To try it, install Pebble's **Dashboard (Plugin Demo)** app and open its settings.
For a tile, choose **home**, then one of Hubitat Control's readings:

| Reading | Shows |
| --- | --- |
| **device** | One light, switch, lock, door or shade |
| **sensor** | One sensor's reading, such as temperature or battery |
| **home_lights** | All your lights together, such as `3 on` |
| **room_lights** | The lights in one room, using the rooms set up in Hubitat |

Plain switches count as lights only if Hubitat or the device's name says so (light,
lamp or bulb), so a fan or a coffee maker is left out.

- **It is read-only.** The plugin has no commands, so nothing using it can switch,
  open or unlock anything.
- **You approve each app.** Pebble asks before a watchface or app may *See your
  Hubitat devices*. That covers every device you exposed in Maker API, locks and
  doors included.
- **Readings can be about five minutes old.** The app showing them decides when to
  ask again; the plugin suggests every five minutes.
- **It works best with Cloud.** The plugin never checks which network you are on.
  It uses your local address only for five minutes after Hubitat Control itself has
  confirmed your hub is there. Otherwise it uses Cloud, and without Cloud the
  reading is unavailable until you open Hubitat Control at home or on your VPN. With
  **Verify Hub Before Sending Token** off there is no such confirmation, so the
  plugin always needs Cloud.

---

## Settings

All of these live on the app's settings page in the Pebble phone app.

### Hub

| Setting | Default | What it does |
| --- | --- | --- |
| **Local URL** | — | The `http://` example URL from Maker API, with your hub's IP |
| **Cloud URL** | — | The cloud example URL, starting `https://cloud.aws.hubitat.com` or `https://cloud.hubitat.com` |
| **Control Mode** | Local | Which route to start on |

### Tiles

| Setting | Default | What it does |
| --- | --- | --- |
| **Refresh Devices** | — | Reads the hub again and updates the choices below, without leaving the page. Anything you have already chosen is kept. |
| **Page 1–4** | Empty | The device for each of the 16 tiles |

**To add a new device:** select it in the Maker API app on your hub, choose
**Refresh Devices** here, pick a tile for it, and save. If you have just changed the
hub settings on the page, save those first.

### Theme and colors

| Setting | Default | What it does |
| --- | --- | --- |
| **Theme** | Hubitat | **Hubitat** is light, with each icon in a circle. **Generic** has filled tiles on black. |
| **Tile colors** | — | One for each state, plus the gaps, the highlight and the page dots. Each theme keeps its own. |
| **Automatic Text Color** | On | Black or white, whichever reads best. Turn off to choose each one; the page warns you when a choice is hard to read. |
| **Reset** | — | Puts the theme's own colours back |

Black-and-white watches have the two themes but no colour choices.

### Device list

| Setting | Default | What it does |
| --- | --- | --- |
| **Show Read-Only Devices** | On | Include sensors and meters, which display a reading but take no commands |
| **Order** | By name | By name, by type then name, or the hub's own order |
| **Dimmer / Volume Step** | 5% | How far one press of up or down moves a level (1–25%) |

### Away from home

| Setting | Default | What it does |
| --- | --- | --- |
| **Cloud Access Available** | On | Turn off if your hub has no cloud access. The app becomes Local-only. |
| **VPN To Home Network** | Off | Turn on if you use a VPN home, so Local is expected to work while away |
| **Verify Hub Before Sending Token** | On | The safeguard described in [Security](#security). Leave it on. |

### Locks and doors

| Setting | Default | What it does |
| --- | --- | --- |
| **Allow Locks And Doors In One Press** | Off | Lets a tile, or hold-to-toggle in the list, unlock doors and open garages. Read the warning first. |

---

## Devices it understands

Worked out from the capabilities your hub reports, most specific first.

| Capability | Shown as | Select | Up / Down |
| --- | --- | --- | --- |
| `Lock` | Lock | lock / unlock | lock / unlock |
| `GarageDoorControl`, `DoorControl` | Door | open / close | open / close |
| `WindowShade` | Shade | open / close | set position |
| `AudioVolume`, `MusicPlayer` | Volume | on/off, or mute/unmute if it has no switch | set volume |
| `SwitchLevel` | Dimmer | on / off | set level |
| `Switch` | Switch | on / off | on / off |
| `Momentary`, `PushableButton` | Button | push | — |
| anything else | Sensor | re-read | — |

Read-only devices show their most interesting reading — temperature, motion,
contact, presence, humidity, illuminance, power, battery and a few more, in that
order. Turn off **Show Read-Only Devices** to leave them out entirely.

### What gets fetched, and when

The hub is asked for its device *list* once, and that list is then reused:

- **First launch** reads every device, works out what each one is, sends the list
  to the watch and caches it.
- **Later launches** send the cached list straight to the watch, so your tiles are up
  before the network is touched — then read live states and fill them in.
- **The cache is dropped** when you choose Refresh Devices, save the settings, or
  change hub or token.
- **The app never shows cached states.** They are read fresh every launch.

A device added in Hubitat after the list was cached will not appear until you
choose **Refresh Devices**, on the watch or in the settings. That is the design, not a bug.

---

## Security

### Your token, and public networks

The Maker API access token is a key to every device you exposed. In **Local**
mode it is sent to a private address like `192.168.1.10` — and on a café, hotel
or airport network, that address very often belongs to somebody else's machine.

So Local mode has to prove it is on the right network first. Before any token
moves, the app makes one **token-free** request to the hub's address. A real hub
identifies itself by refusing an unauthenticated caller (`401`/`403`) or by
answering JSON. Silence, a timeout, or a captive portal answering with HTML all
count as *not home*, and your token is never sent.

What happens then depends on your settings:

| Cloud access | VPN | Away from home |
| --- | --- | --- |
| Yes | either | Falls back to Cloud automatically — `Away - using Cloud` |
| No | Yes | Stops: `Not home - connect VPN` |
| No | No | Stops: `Not on home network` |

In the last two it genuinely stops — the verdict is cached, so nothing further is
attempted. **The app will not poll a network it should not be on.** Refresh
Devices, switching Local/Cloud, or saving settings all re-check immediately, so
walking back in the door costs one button press.

### The URL itself is checked

A token is never sent in clear text anywhere it could leave your network. A URL
is refused outright, with the reason shown on the watch, when it is:

- `http://` to anything that is not a private address. Accepted: `10.x`,
  `172.16–31.x`, `192.168.x`, `127.x`, `169.254.x`, a bare hostname, or a
  `.local` / `.lan` / `.home` / `.internal` name. A public IP or a real domain is
  not.
- missing its `access_token`, or not `http(s)` at all.

So pasting the cloud URL as `http://` instead of `https://`, or pointing the
local URL at a public address, fails closed rather than quietly leaking the key
to your house.

### Locks and doors

Tiles, and hold-to-toggle in the device list, do not act on locks, garage doors or
door controls. A stray touch is easy to make, and unlocking a front door is the one
action here with a physical consequence — so pressing one opens its screen instead.
The press still does something useful, and nothing irreversible.

**Allow Locks And Doors In One Press** turns that off if you want it. Be clear
about what you are choosing: one tap on a tile can then unlock your door or open
your garage, with nothing to confirm it.

### Actions do not fire late

If the watch loses Bluetooth just as you press something, that press does not sit
around waiting for the link to come back.

- **A momentary blip** — a second or two — resumes as you would expect, and the
  press is delivered.
- **Anything longer than about ten seconds** and the press is **discarded**. You
  have walked away; a command you gave before losing the link is no longer a safe
  statement of what you want now, and an unlock arriving minutes later behind
  your back is exactly the wrong outcome.

On reconnecting after a real absence the watch says `Dropped stale actions` and
re-reads every device, so what you see is the state of your home now rather than
whatever it assumed before the link went down.

### What this cannot protect against

Stated plainly, because security features that oversell themselves are worse than
none:

- **The probe proves something at that address behaves like a hub — not that it
  is yours.** A hostile access point that deliberately answers JSON could still
  pass it. This removes the everyday risk of a stranger's router or NAS quietly
  receiving your token; it does not defeat a targeted attacker. If that is your
  threat model, use Cloud away from home, or a VPN.
- **Local mode is plain HTTP.** Hubitat's Maker API offers no local TLS, so on
  your own network the token travels in clear text and anything else on that
  network could read it. This is a property of the hub's API, not of this app.
  If you suspect exposure, regenerate the token in the Maker API app and re-save
  your settings here.
- **The settings page shows your token**, because it holds the URL you pasted.
  Anyone with your unlocked phone can read it.
- **The cached device list** on your phone holds device names, which describe your
  home. If another app shows your readings, the latest states are kept there too.
  No credentials, but not nothing.
- **An app you allow to see your devices could pass on what it reads.** Allow only
  ones you trust. You can withdraw it in the Pebble app.

The watch itself never holds your token, never makes a network request, and
remembers only which mode you last chose, your tile choices by device number, and
your colours. The launcher line gives only how many things were on or open, and
clears after an hour.

---

## Battery

The app is entirely event-driven. **It never polls, and does not run in the
background on either device** — touch is read only while the app is open, there is no
periodic refresh and no checking in with the hub — and the phone-side code shuts down
with the watch app, so a closed app costs nothing at all. Sitting on open tiles, the
only thing scheduled is the timer that closes the app.

| Action | Cost |
| --- | --- |
| Launch | one read of all devices, plus the list and states to the watch |
| Open a device | one read — skipped if states were refreshed in the last 20 s |
| Send a command | the command, plus one confirming read — up to two more if the hub is slow to record the change |
| Drag a dimmer | **one** command, not one per step |
| Idle | nothing |
| Another app showing your readings | one read of all devices, about every five minutes while it is on screen |

That last row applies only if you choose a Hubitat reading in another watchface or
app. Readings asked for within 30 seconds share one request, and after three
failures in a row the plugin stops trying for 15 minutes.

It also does not stay open — see [It closes itself](#it-closes-itself). That is
the single biggest saving available to a watch app, because an app left running
keeps the watch out of the low-power state its watchface sits in.

Failure paths are where a home-control app usually drains a battery, so both are
capped:

- **Watch out of range of the phone.** The watch stops transmitting rather than
  retrying into a dead link, and resumes automatically on reconnect. A press that
  did not make it is only delivered if the gap was momentary — see
  [Actions do not fire late](#actions-do-not-fire-late).
- **Phone with no signal, or in airplane mode.** Local requests give up after 6
  seconds, and after three failures in a row the app stops trying for a minute,
  failing instantly with no radio use at all. Refresh Devices, switching mode, or
  saving settings clears that immediately.
- A hub that answers with an error (a wrong token, say) is a settings problem, not
  a signal one, so it never trips the backoff and stays visible.

---

## Troubleshooting

| The watch says | What it means |
| --- | --- |
| `Set the local URL` / `Set the cloud URL` | Nothing pasted for the current mode. Check the settings page. |
| `URL has no access token` | The URL was pasted without its `?access_token=…` part. Copy the whole line from Maker API. |
| `401 - copy the URL again` | The hub or its cloud refused the saved URL or token. Copy the URL again from Maker API, check that it is complete and ends with the token, and save. |
| `Allow in Pebble app` | Pebble is waiting for you to approve network access. Approve it on your phone, then choose Refresh Devices. Nothing you pressed meanwhile is sent. |
| `Blocked in Pebble app` | You denied this app network access. Change it in the app's permissions in the Pebble app. |
| `No connection to cloud` | The phone has no signal, or Hubitat's cloud did not answer. |
| `Refusing HTTP to a public address` | A `http://` URL pointing somewhere off your network. Cloud URLs must be `https://`. |
| `Not on home network` | You are away, and there is no cloud route configured. Turn on **Cloud Access Available** and add a Cloud URL. |
| `Not home - connect VPN` | You are away with VPN selected — connect the VPN, then choose Refresh Devices. |
| `Hub unreachable - try Cloud` | Local could not reach the hub. Use the **Connection** row to switch to Cloud. |
| `Phone disconnected` | The watch has lost Bluetooth. It resumes on its own when the phone is back. |
| `Dropped stale actions` | The link was down long enough that a queued press was discarded rather than delivered late. States are being re-read. |
| `No devices exposed` | Maker API has no devices selected, or **Show Read-Only Devices** is off and everything you exposed is a sensor. |
| `Local only` on the Connection row | No usable Cloud URL, or **Cloud Access Available** is off. |
| `Cloud access is turned off` | You tried to switch to Cloud with that setting off. |

**Another app shows an error instead of a reading.** `PERMISSION_DENIED` means
Pebble is blocking either that app from seeing your devices, or Hubitat Control from
the network. `AUTH_REQUIRED` means the URLs are missing here or the hub refused the
token. `PLUGIN_UNAVAILABLE` means the hub could not be reached, or you have no Cloud
URL and have not opened Hubitat Control at home in the last five minutes.

**The app closed on its own.** That is the inactivity timeout, not a crash — a
minute with no button or touch and it returns you to your watchface. See
[It closes itself](#it-closes-itself).

**A device is missing**, from the watch or from the tile choices. The list is cached
on purpose. Choose **Refresh Devices**, on the watch or in the settings, after adding
anything in Hubitat. The device must also be selected in the Maker API app on your hub.

**The settings page says the app has closed on the watch.** The Pebble app can only
save settings while Hubitat Control is open on the watch. Open it there again, and the
message goes away.

**The watch says "Choose your tiles".** No tiles are set yet. See
[Choose your tiles](#3-choose-your-tiles). Select still opens the full device list.

**A tile says "Not on the hub".** That device has been removed from Maker API, or
deleted. Add it back there, or choose another in the settings.

**A device shows the wrong state.** Choose **Status → Select** to re-read
everything, or open the device to re-read just that one.

**Everything is slow on a big hub.** Every launch reads all device states. Turn
off **Show Read-Only Devices** to cut the list down to things you can act on.

---

## How it works

The watch holds no credentials and makes no network calls. It sends an operation
code over Bluetooth; the phone-side JavaScript owns the hub connection.

```
src/c/
  main.c              app lifecycle, routes updates to the open windows
  comm.c/.h           AppMessage transport, request queue, link state
  devices.c/.h        the device table and the wire-format parser
  tiles.c/.h          the home screen: tile pages, and the menu as the last one
  look.c/.h           the two themes and their colours
  icons.c/.h          tile icons, drawn as lines so they fit any size
  touch.c/.h          passes the touch sensor from one screen to the next
  device_list.c/.h    the scrolling device list
  device_window.c/.h  one device's control screen
  idle.c/.h           the inactivity timeout that closes the app
  theme.h             screen sizes
src/pkjs/
  index.js            Maker API client, device classification, cache, safeguards
  config.js           settings page
  settings-page.js    fills in the tile choices and handles the colours on it
  look.js             default colours, and the form they are sent to the watch in
plugin.js             read-only readings for other watchfaces and apps
```

**Commands are semantic.** The watch only ever sends `on`, `off`, `level` or
`push`. The phone translates each into the Maker API command that particular
device accepts, so adding a device type touches the JavaScript and one enum, not
every button handler.

**Optimism, then correction.** A press updates the watch immediately so the
screen never feels laggy; the phone then reads the device back once it has
settled — a second for a light, three for a lock — and pushes the real state.

**Layout comes from the screen bounds, not the platform.** Font sizes step with
screen width and round insets scale with the display, so a 260 px circle and a
144 px rectangle are both laid out correctly without per-model special cases.

**The wire format.** Devices cross in chunked records sized to whatever message
buffer the watch could allocate, which it reports at handshake along with how
many rows it can hold — 48 on the oldest hardware, 160 on the largest.

---

## Building from source

With the [Pebble SDK](https://developer.repebble.com/):

```bash
pebble build
pebble install --emulator emery
```

Or on [CloudPebble](https://cloudpebble.repebble.com/): zip this folder with
itself as the single top-level directory, then **Projects → Import → Upload
Zip**. That reads `package.json`, so the platform list, message keys,
dependencies and UUID all arrive already set.

---

## Licence and trademarks

An unofficial community app, not affiliated with, sponsored by, or endorsed by
Hubitat, Inc. "Hubitat" and "Hubitat Elevation" are their trademarks, used here
only to identify the hub this app talks to. No Hubitat branding is reproduced.

The app contains no Hubitat code and embeds no credentials — it talks only to the
Maker API instance you set up yourself, with a token you supply.

See [NOTICE](NOTICE) for full attribution.
