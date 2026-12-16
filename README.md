# PHOENIX ZERO — Native 1980 Arcade Phoenix for M5Stack Cardputer Zero

A faithful, zero-bloat native C11 recreation of the legendary 1980 Amstar / Centuri / Taito arcade fixed-shooter **Phoenix**, engineered specifically for the **M5Stack Cardputer Zero** (Raspberry Pi CM0, 320×170 RGB565 `/dev/fb0` LCD, 46-key `tca8418` matrix keyboard, ES8389 ALSA audio codec, and `APPLaunch`).

## Faithful 1980 Arcade Features

- **All 5 Classic Stages (endless arcade loop with rising speed & aggression):**
  1. **Stage 1 — Yellow Phoenix Fighters:** 16 birds in arching formation, curved figure-8 swoops, and classic bottom-lurker ambushes when fewer than 5 birds remain.
  2. **Stage 2 — Crimson Fast Wave:** Faster coordinated diving formations and authentic snappy Stage 2 fast laser bolts.
  3. **Stage 3 — Blue Giant Phoenixes:** Starts as 8 weaving eggs that can be sniped before hatching into massive 3-part Giant Phoenixes whose **left and right wings can be shot off independently and regenerate** if the center body survives!
  4. **Stage 4 — Pink/Magenta Giant Phoenixes:** Faster hatching, fiercer swoops, and quicker wing regeneration.
  5. **Stage 5 — The Alien Mothership Boss:** Slowly descends toward your ship while launching escort birds and missiles; blast through both the **destructible armored hull** and the **rotating energy conveyor belt** to hit the **Alien Commander** in the cockpit for 1,000–9,000 bonus points!
- **Authentic Deflector Force Field (Shield):** Zaps diving birds and incoming missiles on contact for 2.2 seconds, immobilizes your ship while active, and requires a 5.0-second recharge cooldown (with live HUD charge bar).
- **Real-Time Arcade Sound & Music (ALSA):** Synthesized MN6221AA-style **"Romance de Amor"** on game start, Beethoven's **"Für Elise"** upon destroying the Mothership, plus classic laser, dive squawk, wing-clip, force-field hum, Mothership drone, and explosion SFX.
- **Persistent High Score:** Automatically saved to `~/.local/share/phoenix-zero/highscore.dat`.
- **Extra Lives:** Awarded at 3,000 and 30,000 points (standard Centuri arcade DIP switches).

## Cardputer Zero Controls

All common handheld layouts are active simultaneously—no `Fn` needed during gameplay:

| Action | Keys |
| --- | --- |
| **Move Left** | `Z`, `A`, or `←` |
| **Move Right** | `C`, `D`, or `→` |
| **Fire Laser** | `SPACE`, `J`, `F`, or `↑` |
| **Deflector Shield** | `K`, `ENTER`, `X`, `S`, `SHIFT`, or `↓` |
| **Pause** | `P` or `TAB` |
| **Mute Audio** | `M` |
| **Controls Help** | `H` or `FN + H` |
| **Return to APPLaunch HOME** | Hold `ESC` (~1 second), or `ESC` on Title Screen |

*(Native Cardputer Zero shortcuts like `Fn+S`/`Fn+D` volume and `Fn+U`/`Fn+I` brightness continue to work normally.)*

## Installing on Your Cardputer Zero

### Directly on the Cardputer Zero (Wi-Fi)
Open the **CLI** app from your Cardputer Zero HOME screen and run:

```bash
wget -O /tmp/phoenix-zero_1.0.0_arm64.deb https://github.com/simonsmith4569/phoenix-zero/releases/latest/download/phoenix-zero_1.0.0_arm64.deb
sudo apt install --no-install-recommends /tmp/phoenix-zero_1.0.0_arm64.deb && systemctl --user restart APPLaunch.service
```

### Or over SSH from a Computer
```bash
scp dist/phoenix-zero_1.0.0_arm64.deb pi@<cardputer-ip>:/tmp/
ssh pi@<cardputer-ip> "sudo apt install --no-install-recommends /tmp/phoenix-zero_1.0.0_arm64.deb && systemctl --user restart APPLaunch.service"
```

**Phoenix Zero** will immediately appear in your **APPLaunch HOME** screen with its custom pixel-art tile icon!

## Building from Source

### Cross-Compile ARM64 Binary & `.deb` on x86_64 Linux
```bash
sudo apt install gcc-aarch64-linux-gnu
make deb
```

### Build Directly on the Cardputer Zero
```bash
make native
sudo install -m 0755 build/native/phoenix-zero /usr/bin/phoenix-zero
```

### Run Automated Verification Tests
```bash
make test
```
