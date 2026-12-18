# LAN presence (experimental)

Each player runs their **own** copy of the game on their own PC and their own save.
The plugin sends your position, heading, speed, health and model over UDP, and every
other PC shows you as a stand-in character that walks where you walk.

What it does **not** do: it does not share the world, vehicles, NPCs, combat damage, missions
or story progress. Players should be in the same area of the map to see each other.

**Status: untested in game.** The network layer and the menu layout are covered by
automated tests (`probe/build/coop_net_regression.cpp`, `coop_regression.cpp`). Stand-in
spawning and movement in the real game has not been run by the author; read `shvi/shvi.log`
(lines starting with `story_probe: LAN`) when reporting problems.

## Using it: the LAN page of the F8 menu

1. Everyone sets the same room code once in `runtime/shvi/coop.ini` (`net_code`), and a name (`net_name`).
   Leave `net_code` empty for an open room (anyone on the network can join).
2. In game press **F8** (the 4 PLAYERS CO-OP menu) and open **LAN** (last row).
3. One player chooses **Host a game**. The page then shows this PC's address.
4. The others choose **Find games on the network**. Hosts using the same room code appear in the
   list as `Name  address  players/4`; select one to join.
5. **Stop hosting** / **Disconnect** ends the session. Up to 4 players (the host plus 3).

The search runs for about 8 seconds (press it again to repeat). **Join saved address** appears
when `net_host` is set in `coop.ini`; use it if the search cannot see the host (see below).

Allow UDP port 27960 inbound on the host PC (Windows Firewall). If you run VODKA inside
Sandboxie, the sandbox must be allowed to open network ports and to broadcast.

### Optional: auto start from coop.ini

```
net_mode = host            # or: join
net_host = 192.168.0.10    # join only
net_port = 27960
net_name = Alice
net_code = our-secret-room
```

With `net_mode = off` (default) nothing is opened until you use the menu.

## How the search works

The searching PC broadcasts a small `Discover` packet to the local network (and to this PC, for a
host on the same machine). A host with the same room code answers with its name and player count.
Routers and some Wi-Fi "client isolation" settings block broadcasts. In that case use
`net_host` in `coop.ini` and **Join saved address**.

## How it behaves

- Topology: star. Joiners talk only to the host; the host relays states to the others.
- Rate: 20 updates per second, rendered with 100 ms of interpolation.
- A player who goes silent for 3 seconds is dropped and their stand-in is removed.
- A remote player in a vehicle is shown teleporting along the vehicle's path (their vehicle
  does not exist on your PC).
- Stand-ins are treated as teammates: local clones will not target them.
- `net_code` only separates rooms and filters stray packets. It is **not** encryption or
  authentication; use it on a trusted LAN only.

## Launcher hash check

`Play-Coop.cmd` verifies `story_probe.asi` against `SHA256SUMS.txt` and `PROVENANCE.json`.
After rebuilding the plugin, replace the old hash in both files with the new one
(`Get-FileHash story_probe.asi`).

## License

The project is GPLv3. If you distribute this modified plugin, you must also publish its source.
