# Multiplayer: split screen, LAN and internet

Plan for the milestone "Multiplayer: split screen, LAN and internet". Step 1 is built. It
comes after "Gameplay: pizza delivery" (`gameplay.md`), whose `walker` and `delivery` it
makes per player. Checked against `release/v0.0.1` at 7117898. "Estimate" marks this plan's
arithmetic; "Not verified" what no source or measurement confirmed. Links are in section 8.

## 1. Split screen

**What assumes one player today** (all checked in the code):

| Where | What | Change |
|---|---|---|
| `PC_WORLD` | `car`, `handling`, `car_damage`, `car_z`, `car_vz`, `fuel`, `throttle`, `sensor`, `view`, `sea_steps`, `sunk`, `sails`, `sail_steps`, `touching`, `touch`; `boats.aboard`, `van` | one `PC_PLAYER` each, in `PC_WORLD.players[PC_MAX_PLAYERS]` with `player_count`; `PC_HIT_CAR`'s `index` names the player |
| `pc_step_world(w, input)` | one `PC_INPUT` (step 1, done): the held controls, the wheel, and what F, B and R ask for once, which the scene keeps until a step takes it | `pc_step_world(w, inputs[])`: a `PC_INPUT` per player holds the controls and those requests, so that the step's inputs are all that changes a world |
| The camera is in the world | `w->view.position` decides what is "out of sight" or "nearest" in `world_traffic.c` (relocation), `people_spawn.c`, `people_places.c`, `people_threat.c`, `events.c`, `event_route.c`, `boat_sail.c`, `boat_wakes.c` | one helper: the distance to the nearest player's view. Relocation and events need "out of sight of all"; walkers are shared out by the weights in reach of each view, within `PC_MAX_PEOPLE` 192 |
| Events | an emergency crosses "a junction the player is about to reach" | pick the player in turn, from the events' own generator |
| Solver | the car goes last in `_PC_SCRATCH`; only it has a height | every player's car last, in order; they collide with each other (`PC_HIT_CAR` on both sides) |
| `PC_DRIVE_SCENE` | `previous_view`, one `ground` cache and pool, `instrument`, node ids `car`, `sensor`, `sprite` | a `PC_VIEW` per player: `previous_view`, ground cache, instrument state |
| Ground | 81 textures in a 9 x 9 window around one camera; `BUDGET` 140 blocks a step | a cache and pool per view (2 x 81); the budget is shared, the view with a cell in sight missing first. Never more baking a step than now |
| Effects | `smoke` and `tracks` are rings sized for "the player and the two nearest" | the same rings; sources chosen by nearest view. `test_smoke` must still pass with 2 players |
| Sound | one listener at the origin, one engine, the four nearest of the traffic | one engine voice per player; every other source is heard by its nearest view, without panning. Mute stays global |
| Graphics | `pc/graphics.h` has no viewport or clip | `pc_set_graphics_viewport` (SDL viewport and clip, `src/hardware`); `pc_get_graphics_size` gives the viewport's, so the drawing does not change |
| Input | `pc_read_controls` joins the keyboard with the first gamepad; key events carry no device | section "devices" below |

- **How many:** `PC_MAX_PLAYERS` 4 in the data; 2 on screen, side by side (the camera looks
  ahead along the screen's up, so tall halves suit it); 3 and 4 in quarters only on the GPU.
- **CPU renderer:** a frame is 12 to 20 ms for one view (`map.md`), and what it pays per object
  (canopies, buildings, lamps) it pays per view. Two views do not fit 60 fps: the target is 2
  players at 30 fps with each view's CPU limits halved. Measure before promising it.
- **Devices:** on a join screen the first key or button of a device takes the next free seat:
  keyboard A (WASD, Space, H, F), keyboard B (arrows, right Shift, right Ctrl, Enter) and each
  gamepad (`gamepad.c` opens them all; `pc_read_seat_controls(seat)`). With one player the
  keyboard and the first gamepad stay joined. A lost pad pauses until the seat is taken again.
- **Size:** `sizeof(PC_WORLD)` is 4 156 976 bytes (x86-64 GCC; its header says "about 3 MiB").

## 2. Network model

Facts: 120 Hz fixed step; a world is plain data and repeats itself for the same inputs on one
build. Of its 4.16 MB about 3.9 never change after `pc_apply_level` (tiles 0.80, heights 1.40,
traffic map 0.93, walk map 0.48, buildings, props, rails, routes); about 0.12 MB moves (48
traffic cars x 400 B, 192 boats x 344 B, 192 people x 84 B, bodies, damage: measured sizes,
Estimate of the sum). 67 files of `src/game` and `src/physics` call `sinf`, `cosf`, `atan2f`,
`powf` or `expf`, which differ between C libraries; `collision.c` is SSE2 or scalar; WASM scalar.

| | Deterministic lockstep | Rollback | Host-authoritative state sync |
|---|---|---|---|
| Sent | inputs only (a few bytes a step) | inputs only | inputs up, snapshots of the 0.12 MB down, most urgent first |
| Needs bit-equal worlds | yes: one drifted bit ends the match | yes | no: the host's state replaces the client's |
| Linux, Windows and web together | no, without replacing libm and fixing SIMD and compiler | no | yes |
| Latency | every input waits for the slowest peer | hidden, by re-running steps | own car predicted; others arrive late and are blended |
| Cost | none | saving a world and re-running up to 12 steps a frame at 100 ms, with 48 vehicles and 192 people each; smoke, tracks and sound, read after each step, would repeat | packing and applying snapshots |
| Joining a running match | needs a state transfer anyway | the same | the same code as a snapshot |

**Recommendation: host-authoritative state sync, with every peer running the whole world.**

- The host runs the one `PC_WORLD` with N players: the split-screen world. Guests send their
  `PC_INPUT`s (each packet repeats the unacknowledged ones) and never write the host's world.
- A guest loads the same level (version and level hash checked on joining), so the static 3.9
  MB is never sent. It steps its own copy with its inputs and the others' last known ones:
  the world is nearly deterministic, so this stays close, and is the prediction.
- The host sends snapshots (30 a second; 60 on a LAN), each record stamped with its step:
  players always, the rest by priority (near the guest, long unsent, just hit). The guest sets
  its own car to the host's and drives again its unacknowledged inputs; all else is blended
  toward the host's over a few steps, or jumps past `JUMP`, as a relocation does today.
- Estimate: 1200-byte packets at 30 a second are 36 KB/s per guest; a traffic car (pose,
  velocities, state, route) fits in about 40 bytes, so all 48 fit in two packets.
- Records are written field by field, little-endian, never a struct's bytes: enums, `bool` and
  padding differ between compilers, and the peer is not trusted (section 4).
- Lights come from `traffic.step` alone. No host migration: the match ends with the host.

## 3. Connecting without official servers

The star has one rule that helps: **only the host must be reachable**. The group picks as host
whoever has the best connection (a forwarded port, IPv6, or an "open" NAT).

| Way | Works when | Fails when | Needs |
|---|---|---|---|
| LAN, found by UDP broadcast | same network | guest Wi-Fi isolation; then type the address | sockets |
| Direct address, port forwarded | the host has a public IPv4 and sets the router | CGNAT (the router's own address is not public); no access to the router | sockets |
| IPv6 | both have it and the host's router lets the port in | many home routers block inbound IPv6; many networks have none | sockets |
| UPnP IGD, NAT-PMP | the router has it on | off by default on many routers; useless behind CGNAT | miniupnpc, libnatpmp |
| UDP hole punching: a public STUN server tells each peer its address, and two pasted codes carry them | most home NATs. A 2025 measurement of libp2p found about 70% of attempts succeed; a 2005 study, 82% of NATs | **symmetric NAT** (a new port per destination) on one side with a strict NAT on the other; **CGNAT** and mobile data are often like that. Nothing in the game can fix it | libjuice |
| Relay (TURN) | always, if someone runs it on a public address | nobody has one; public free TURN servers do not exist in a dependable form | libjuice has a small server; coturn |
| VPN overlay (Tailscale, ZeroTier, others) | nearly always: Tailscale falls back to its own relays, and the game then uses "direct address" | every player installs it and joins one network; broadcast discovery may not cross it (Not verified) | nothing in the game |
| Steam, Epic Online Services | their relays cover every NAT | accounts and their SDKs; see licences | proprietary SDK |
| Web build | WebRTC data channels, the offer and the answer copied by hand | no raw UDP in a browser, so no LAN discovery and no direct address; the same NAT limits as hole punching; browsers may time out a slow exchange | browser API |

- **Ladder**, in the game's order: the LAN list; address and port (covers forwarding, IPv6 and
  any VPN overlay); join code. When a code fails the game says so, and names the ways out:
  another host, a VPN overlay, a relay.
- **Join code:** the host's ICE description (credentials and candidates) packed into text; the
  guest pastes it and gets an answer code for the host. One exchange per guest, over any chat.
- **Public STUN** (`stun.l.google.com:19302`, `stun.cloudflare.com:3478`): free, with no
  guarantee of service. Keep a list in a text file and try them in order.

**Libraries and licences.** The game is WTFPL with a GPL-3.0 port inside (`pc_process_vehicle`
and the like), so the binary that links it is GPL-3.0: all it links must be GPL-compatible.

| Library | Licence | With GPL-3.0 | Notes |
|---|---|---|---|
| SDL_net 3 (3.2.0, May 2026) | zlib | yes | datagram and stream sockets, IPv4 and IPv6, DNS that never blocks; no reliability layer. Broadcast and Emscripten: Not verified |
| ENet (1.3.18, 2024) | MIT | yes | reliable UDP in C, but it owns its socket (no ICE under it, no browser) and upstream is IPv4 only; the zpl-c fork adds IPv6 |
| libjuice | MPL-2.0 | yes (MPL 2.0 section 3.3, unless a file is marked "Incompatible With Secondary Licenses") | ICE over UDP in C, no dependencies, STUN and TURN client, small TURN server; no encryption |
| libdatachannel | MPL-2.0 since 0.18 | yes, same | WebRTC data channels with a C API (`rtc/rtc.h`); C++17, with libjuice, usrsctp and a TLS library. The only way for a native build to talk to a browser. `datachannel-wasm` (MIT) is its C++ wrapper for Emscripten |
| miniupnpc, libnatpmp | BSD-3-Clause | yes | port mapping on the host's router |
| GameNetworkingSockets | BSD-3-Clause | yes | Valve's transport with ICE; you bring signalling, STUN and TURN; heavy dependencies. Not Steam's relays |
| Steamworks SDK | proprietary | **no**: Valve's own page says the SDK is incompatible with GPL-like licences | also needs the game on Steam |
| Epic Online Services SDK | proprietary | treat as **no**; its terms do not address it | free of charge, needs a developer account |

- **Recommendation:** SDL_net for sockets, libjuice for join codes, the browser's own
  `RTCPeerConnection` through a small Emscripten JS library on the web, and one protocol of our
  own (sequence numbers, acks, a few reliable messages) above all three. Not ENet: it cannot run
  over ICE or in a browser. libdatachannel only for decision 4; Steam and Epic only for 6.

## 4. Security and privacy

- **Every byte from the network is hostile**, on the host and on a guest. Lengths, counts and
  above all indices (the world is indices into fixed arrays) are checked before use; a bad
  packet is dropped whole. Unpacking is fuzzed in a test.
- **A guest sends inputs only:** no commands, files, levels or positions. No level is taken
  from a peer: both sides ship the same one and compare a hash.
- **Handshake:** the host answers an unknown address with a challenge no larger than the
  request (no amplification) and keeps no state until it comes back; then it checks version,
  level hash, a free seat and the match's random token. Attempts per address are limited; 10 s
  of silence frees a seat. The host can kick and close the match. UPnP is opt-in, short-leased.
- **No encryption in the first version.** A socket's or libjuice's traffic can be read and
  altered on the path (the browser encrypts WebRTC's); the token stops blind strangers only.
  Monocypher or libsodium could add it (licences Not verified).
- **What players reveal:** each peer of a direct match sees the others' public IP addresses
  (roughly city and provider) and can flood them. A join code holds the public and the LAN
  addresses: give it to friends, never post or stream it. The STUN operator sees the address,
  not the game; a VPN overlay's knows who met; a relay's sees all the traffic.

## 5. Where it lives

| Layer | Files | What |
|---|---|---|
| `pc_game` | `include/pc/player.h`, `include/pc/input_step.h`, `world_players.c`, `world_eyes.c` | `PC_PLAYER`, `PC_INPUT`, the nearest-view helper; the rest is edits to the 29 files of `src/` that name `w->car` |
| `pc_hardware` | `graphics_viewport.c`, `seats.c`, edits to `gamepad.c`, `keyboard.c`, `app.c`, `app_events.c` | viewport; devices to seats; events carry a seat in `PC_EVENT.other` |
| `pc_demo` | `drive_scene_views.c`, `draw_split.c`, `join_scene.c`, `lobby_scene.c`; edits to `draw_world.c`, `draw_instrument.c`, `drive_scene_bake.c`, `drive_scene_sound.c` | a `PC_VIEW` per player; the join and lobby screens (with #60's design) |
| `pc_net` (new, `src/net/`, no SDL, links `pc_game`) | `include/pc/net.h`, `net_pack.c`, `net_records.c`, `net_snapshot.c`, `net_priority.c`, `net_apply.c`, `net_predict.c`, `net_channel.c`, `net_session.c`, `net_host.c`, `net_guest.c`, `net_code.c` | bytes, each record, what to send first, applying and blending, the own car's replay, sequence and acks, the handshake, join codes as text |
| `pc_hardware` | `include/pc/link.h`; `link_udp.c`, `link_lan.c` (SDL_net), `link_ice.c` (libjuice), `link_map.c` (miniupnpc), `link_web.c` and `link_web.js` (Emscripten) | `PC_LINK`: opaque, sends and receives datagrams to numbered peers. The only files that include a network library |

- `pc_net` reaches a `PC_LINK` through function pointers, so tests give it one in memory with
  latency, loss, duplicates and reordering. The scene steps `pc_net` once per fixed step, before
  `pc_step_world`; drawing never reads the network. Libraries come by `FetchContent`, pinned.

**Tests:** `players` (one player gives today's world byte for byte over a recorded run; two
collide, sink, are towed and deliver apart; nothing is relocated in sight of either), `scene`
(two views on the CPU), `net_pack` (records there and back; cut and random packets never write
outside), `net_session` (host and guest in one process at 100 ms and 5% loss end within a few
pixels, on the SIMD and scalar builds; joining late; a silent guest; a wrong version, hash or
token), `net_code`, `link` (two sockets on 127.0.0.1).

## 6. Open decisions

1. **How many players.** Recommend 2 on one screen; 4 over the network, a view per machine.
2. **Split screen on the CPU renderer.** Recommend 2 players at 30 fps if it fits, else GPU only.
3. **Together or against.** Recommend each player's own orders and money from the same
   pizzerias, shown side by side: no new rules. A shared purse can follow.
4. **Web with native in one match.** It costs libdatachannel (C++, a TLS library) in the native
   build. Recommend no: web with web, native with native, the same protocol above.
5. **Encryption in the first version.** Recommend no, with section 4's warning; an issue later.
6. **Steam or Epic later.** Only once the GPL-3.0 port is out of the shipped binary, or its
   author allows it. Recommend deciding when a store release is planned.
7. **A relay run by a player.** Recommend a page in the guide, not a screen in the game.
8. **A second keyboard seat.** Recommend yes: two players without any gamepad.

## 7. Issues, in order (split screen first: N players in one world is what a host runs)

Step 1 is issue #87, and so on in order to step 15, issue #101.

1. **Give the step every input of a player.** (Done, `test_input`; its `world_digest.h` is for step 2 too.) `PC_INPUT` holds the controls, the zoom and the
   requests (F, B); the scene no longer writes the world on a key. Done when: a recorded run
   gives the same world as before. Depends on: the gameplay milestone (`asked`, `walker`).
2. **Hold several players in the world.** `PC_PLAYER`, `players[]`, `PC_HIT_CAR` by index;
   every reader of `w->car` names a player; still one player in the game. Done when: all tests
   pass; `test_players` proves one player is the same world byte for byte. Depends on 1.
3. **Make the world's rules count for every player.** Nearest view for relocation, people,
   events, boats; players collide; each sinks, is towed, fuels, boards and delivers. Done when:
   `test_players`' two-player cases, and `junctions` and `map` with 2 players, pass. Depends on 2.
4. **Draw a view per player.** The viewport, `PC_VIEW`, an instrument each, a ground cache and
   pool per view with one budget. Done when: two halves show two cameras on both renderers,
   with nothing baked while drawing; `scene` draws it on the CPU. Depends on 2.
5. **Share effects and sound between views.** Smoke, tracks, water sprites and the mix by
   nearest view; an engine each. Done when: their tests pass with 2 players. Depends on 3, 4.
6. **Seat the players: devices and the join screen.** All gamepads, two keyboard seats, hot-plug.
   Done when: two players start with any mix of devices; one plays as today. Depends on 4, #60.
7. **Measure and limit split screen.** CPU and GPU, native and web; the CPU limits per view.
   Done when: the numbers are in this file and decision 2 is taken. Depends on 5 and 6.
8. **Pack the world's moving state.** `net_pack.c`, the records and their checks. Done when:
   `test_net_pack` passes, fuzzing included. Depends on 3.
9. **Play host and guest over a link in memory.** Session, snapshots by priority, the own
   car's replay, blending, joining late. Done when: `test_net_session` passes. Depends on 8.
10. **Play on a LAN.** `link_udp.c`, `link_lan.c`, the handshake, the lobby: host, matches
    found, join by address and port (IPv4, IPv6). Done when: two machines on one network play;
    `test_link` passes; a wrong version or token is refused with a message. Depends on 6 and 9.
11. **Join over the internet with codes.** `link_ice.c`, `net_code.c`, the STUN list, the
    two-code screen. Done when: two home connections play through a code; a pair that cannot
    is told why, and what to try, within 15 s. Depends on 10.
12. **Open the host's port by itself** (optional). UPnP and NAT-PMP, opt-in. Done when: the
    shown address is reachable, or the game says why not; no mapping is left. Depends on 10.
13. **Play in the browser.** `link_web.c` and its JS: data channels, the same codes screen.
    Done when: two Chrome tabs on different networks play. Depends on 11.
14. **Harden the host.** Limits per address, kick, closing the match, the lobby's privacy lines,
    a review of every index read from a packet. Done when: its findings are fixed; a flood of
    bad packets does not slow a match. Depends on 10.
15. **Tune on real networks and write the player's guide** (port forwarding, IPv6, VPN overlays,
    a relay, CGNAT). Done when: four players hold a match at 150 ms and 2% loss; the guide is
    in `docs/`. Depends on 11 and 14.

## 8. Sources

- SDL_net 3: <https://discourse.libsdl.org/t/announcing-the-sdl-net-3-official-release/68298>, <https://wiki.libsdl.org/SDL3_net>; ENet: <https://github.com/lsalzman/enet>, <https://github.com/zpl-c/enet>
- libjuice, libdatachannel: <https://github.com/paullouisageneau/libjuice>, <https://libdatachannel.org/>, <https://github.com/paullouisageneau/datachannel-wasm>; port mapping: <https://miniupnp.tuxfamily.org/>
- Valve, Epic: <https://github.com/ValveSoftware/GameNetworkingSockets>, <https://partner.steamgames.com/doc/sdk/uploading/distributing_opensource>, <https://partner.steamgames.com/doc/features/multiplayer/steamdatagramrelay>, <https://onlineservices.epicgames.com/licensing>
- Licences: <https://www.mozilla.org/en-US/MPL/2.0/FAQ/>, <https://www.gnu.org/licenses/license-list.html>
- Browsers: <https://emscripten.org/docs/porting/networking.html>, <https://web.dev/articles/webrtc-datachannels>, <https://github.com/w3c/webrtc-pc/issues/2945>
- NAT: <https://arxiv.org/html/2510.27500v1> (70%), <https://www.usenix.org/legacy/event/usenix05/tech/general/full_papers/ford/ford_html/index.html> (82%), <https://tailscale.com/blog/nat-traversal-improvements-pt-1>, <https://tailscale.com/pricing>; STUN: <https://developers.cloudflare.com/calls/turn/overview/>
- Determinism: <https://gafferongames.com/post/floating_point_determinism>, <https://arxiv.org/pdf/1705.09704>
