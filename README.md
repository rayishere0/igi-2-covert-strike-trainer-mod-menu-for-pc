# I.G.I. 2: Covert Strike — Trainer (PC, retail)

A standalone trainer for the retail PC game **I.G.I. 2: Covert Strike**
(`igi2.exe`, any retail version). One exe, no installer, no DLLs, no internet.
Drop it in the game directory, run the game, run the trainer, press
**F2–F6**.

> **This is a fan-made tool for the single-player game you own.** It only
> touches the memory of the `igi2.exe` process on your own machine. It
> does not modify the game files, and it is not affiliated with Innerloop
> Studios, Codemasters, or any current owner of the game.

## How to use

1. Copy `IGI2Trainer.exe` into the IGI 2 game directory (next to `igi2.exe`).
2. Run the game (`igi2.exe`).
3. Run the trainer (`IGI2Trainer.exe`). It stays on top; alt-tab to it to
   see the cheat list and the link status.
4. Press **F2–F6** any time while the game is focused — the trainer
   registers them as global hotkeys, so they work even when the game
   window is in front. The notification bar at the top-left flashes
   `CHEAT <NAME> ACTIVATED!` (or `DEACTIVATED!`), the way the game
   flashes its own messages.
5. Close the trainer window to quit. The cheats turn off with it
   (Infinite Health restores the original max damage on exit).

If the status line says **"ACCESS DENIED"**, the game is running
elevated — right-click the trainer and **Run as administrator**.

## Cheats

| Key | Cheat | What it does |
|-----|-------|--------------|
| F2 | Infinite Health | The player cannot die. Sets the engine's own invincibility flag, resets accumulated damage to 0 every 100 ms, and raises the damage ceiling so a single huge hit cannot one-shot you. |
| F3 | Infinite Ammo | Sets the engine's unlimited-ammo flags (player + weapon), keeps both magazines at 999, and tops up the reserve ammo for every ammo type to 9999. |
| F4 | All Weapons | Gives you every weapon type the current mission loaded. Flips the "owned" flag on each weapon in the player's inventory and tops up their ammo. (Weapons are per-mission — you get the weapons that mission has.) |
| F5 | No Recoil | Zeroes the weapon's live kickback angles every 100 ms, so the aim never kicks when you fire. |
| F6 | No Reload | Keeps both magazines at 999, so the clip never empties and the reload state never starts. |

**States in the window:** `ON` = actively writing. `ARMED` = the
cheat is on but there is no target yet (you are in a menu, or no weapon
is equipped — it starts working the moment you are in a mission with a
weapon). `OFF` = toggled off. `UNVERIFIED` = the cheat's mechanism could
not be pinned down, so the trainer refuses to run it (none of the five
ship this way — see below).

The window is intentionally minimal: the title, one status line, the
five cheats, and the detected exe version in the footer. Everything
else lives in this README.

## Requirements

- **Any retail `igi2.exe`.** The trainer detects the exe version (shown
  in the footer) and does not gate on it: on 1.0 it uses the known
  player-pointer address; on any other version it finds the player
  pointer at runtime by scanning the exe's memory and validating what
  it finds before writing (see "Addresses"). The 1.3 / scan path is
  **unproven** until it is tested against a real 1.3 exe — if it does
  not connect there, the cheats will show `ARMED` and nothing is written.
- Windows 7 or later, 32-bit or 64-bit Windows. The trainer itself is a
  32-bit exe (the game is 32-bit).

## Building

**MSVC** (from a Developer Command Prompt, in this directory):

```bat
build.bat
```

**MinGW** (32-bit toolchain — the `i686` one, not `x86_64`):

```sh
cmake -B build -G "MinGW Makefiles" -DCMAKE_C_COMPILER=i686-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=i686-w64-mingw32-g++
cmake --build build
```

Produces `IGI2Trainer.exe`. No external dependencies — plain Win32 API
only (`user32`, `gdi32`).

(Cross-compiling from Linux: the `MinGW Makefiles` generator is
Windows-only, so use `-G "Unix Makefiles"` there instead — the rest of
the command is the same. The CMakeLists handles the GUI subsystem and
the static runtime for both cases.)

## Addresses — verification status

Every address in `addresses.h` comes from
[ShahriyarB/igi2-decomp](https://github.com/ShahriyarB/igi2-decomp),
the C reconstruction of the retail 1.0 exe (built from the retail exe +
its build PDBs). Nothing was guessed. The evidence for each address is
cited in the comment above it in `addresses.h` (decomp symbol, file,
line).

**How a version is handled:** the trainer tries the known 1.0
`Game_ptGame` address first (fast path). If that fails, it scans the
loaded exe image for the instructions that load the player pointer
(`mov reg,[addr32]` / `mov eax,moffs32`) and validates each candidate
with the same chain + sanity checks — the first candidate that passes
is used. The scan only reads; nothing is written until a candidate
passes validation. The one assumption is that the struct offsets are
the same across versions (layouts rarely change between patches). If a
version moved a field, the scan fails its checks safely and the cheats
stay `ARMED`. The 1.3 / scan path is **unproven** until tested.

| Cheat | Mechanism | Status | Evidence |
|-------|-----------|--------|----------|
| F2 Infinite Health | `HumanPlayer_t.isInvincible` (player+3350) + reset `tHumanDamage.vDamage` (player+1020) + raise `vMaxDamage` (player+1024) | **VERIFIED** | `Game_ptGame` 0x834e218 (`igi2_globals.h:3890`); `Game_s.aptPlayerQTaskRef` +224 (`igi2_types.h:27498`); player is entry [2] (`Game_GetPlayerQTask`, `src/j/0/game.c:1853`); `HumanPlayer_t.isInvincible` +3350, `isUnlimitedAmmo` +3351 (`igi2_types.h:27408-27409`); `Human_s.tHumanDamage` +1020 (`igi2_types.h:26995`); `vDamage` +0 / `vMaxDamage` +4 (`igi2_types.h:19613-19614`); death = `vDamage >= vMaxDamage` (`src/j/0/humanai/humanai.c:10970`). |
| F3 Infinite Ammo | `isUnlimitedAmmo` flags (player+3351, weapon+60) + clip ammo (weapon+124 / +152) + reserve ammo (walk `tActiveAmmoTypes`, `AmmoTypeItem_s.nAmmoCount`) | **VERIFIED** | Player chain as above; `Human_s.ptWeaponQTask` +1320 (`igi2_types.h:27004`); `Weapon_s.tPrivate` +40 (`igi2_types.h:20299`); `tPrivate.isUnlimitedAmmo` +20, `atFireTypeData` +64, `tActiveAmmoTypes` +148 (`igi2_types.h:20270, 20281, 20286`); `WeaponFireTypeData_s.nAmmoCount` +20, sizeof 28 (`igi2_types.h:20256, 20262`); `AmmoTypeItem_s.nAmmoCount` +8 (`igi2_types.h:20338`); fire decrements the reserve (`src/j/0/weapons/weapon.c:1006, 1184, 1266`). |
| F4 All Weapons | Walk `tActiveWeaponTypes`, set `WeaponTypeItem_s.isActive = 1` and top up `anFireTypeAmmoCount[0..1]` on every node | **VERIFIED** | `tPrivate.tActiveWeaponTypes` +136 (`igi2_types.h:20285`); `WeaponTypeItem_s` sizeof 32, `anFireTypeAmmoCount` +8, `isActive` +28 (`igi2_types.h:19676-19682`); items pre-exist with `isActive == 0` — `Weapon_EnableWeaponType()` only flips that byte (`src/j/0/weapons/weapon.c:2876`). |
| F5 No Recoil | Zero `Weapon_s.tPrivate.vAlphaKickBack` (weapon+84) and `vGammaKickBack` (weapon+88) every 100 ms | **VERIFIED** (value-freeze) | `tPrivate.vAlphaKickBack` +44, `vGammaKickBack` +48 (`igi2_types.h:20276-20277`); the fire code reads them and applies them to the aim (`src/j/0/weapons/weapon.c:980-981, 1020-1021`); `Weapon_SetKickBack()` writes them (`weapon.c:1811-1820`). The classic NOP-patch variant is **UNVERIFIED** (see below) — the value-freeze achieves the same effect without touching code. |
| F6 No Reload | Keep both magazines (`WeaponFireTypeData_s.nAmmoCount`, weapon+124 / +152) at 999 | **VERIFIED** (value-freeze) | Same clip offsets as F3; the reload state starts when the clip hits 0 (`src/j/0/weapons/weapon.c:1006, 1184, 1266`). The NOP-patch variant is **UNVERIFIED** (see below). |

**Player pointer chain** (all five cheats resolve through it, re-resolved
every 100 ms):
`Game_ptGame` (0x834e218) → `Game_s` → `aptPlayerQTaskRef[2]` (Game+232)
→ `QReference_s` → `pxObject` (+8) → `HumanPlayer_t` → `ptWeaponQTask`
(+1320) → `Weapon_s`.

The trainer validates every hop (non-null, inside 32-bit user space,
and a sanity read: `vMaxDamage` must be a plausible positive float and
`isInvincible` must read 0 or 1). If any hop fails, that cheat reports
`ARMED`/`OFF` and nothing is written. On 1.0 the chain starts at the
known `Game_ptGame` (0x834e218); on other versions the trainer finds
that address with the runtime scan first.

## What is UNVERIFIED (and why it is not in the trainer)

The **byte-patch (NOP) variant** of No Recoil / No Reload is
**UNVERIFIED**. The decomp gives function *names* but not their code
addresses, so the exact instruction to NOP can only be pinned down from
the 1.0 exe itself. The slots are kept in `addresses.h`
(`kPatchRecoilVa`, `kPatchReloadVa`) as `0` (disabled). The value-freeze
cheats above achieve the same effect without touching code, so nothing
is lost — but if you want the classic patch, confirm the instruction
address first (below) and fill the slot in; the trainer will then need
the small patch/restore path adding.

## Confirming an address (Cheat Engine, against your own exe)

If you ever need to re-confirm an address (a cheat not working, or the
scan failing to find the player on a new version), do it against your
own `igi2.exe` in Cheat Engine:

1. Run the game, load a mission, attach Cheat Engine to `igi2.exe`.
2. **Player object:** add the address `0x834e218` (4-byte pointer).
   That is `Game_ptGame` on 1.0. On another version the address is
   different — that is what the trainer's scan finds at runtime. If
   the scan ever fails to find it, disassemble the exe and look for
   the `mov reg,[addr32]` instructions that load the Game pointer;
   the address that passes the chain below is the one to use.
   Follow it (`Game_s`), then `+232`, then `+8` — that is the
   `HumanPlayer_t*`. At that address `+3350` (byte) is `isInvincible`;
   `+1020` (float) is current damage, `+1024` (float) is max damage.
   Take a hit and watch `+1020` rise; set it to 0 and the health bar
   refills.
3. **Weapon object:** at the player `+1320` (4-byte pointer) is the
   `Weapon_s*`. At that address `+84` / `+88` (float) are the live
   kickback angles — fire the gun and watch them spike, then settle.
   `+124` / `+152` (4-byte) are the two magazine counts.
4. **All Weapons:** at the weapon `+176` is the `tActiveWeaponTypes`
   list head. Follow it; each 32-byte node has `isActive` at `+28`.
   Set them all to 1.
5. **A NOP-patch address:** in the disassembler, go to
   `HumanPlayer_RunActionReload` / `Weapon_Reload` (reload) or the fire
   path that reads the kickback (recoil), find the instruction that
   decrements the clip / applies the kick, and note its address. Only
   then put it in `addresses.h`.

## Files

| File | What it is |
|------|-----------|
| `main.cpp` | Win32 window, global hotkeys (F2–F6), notification bar, all UI drawing (GDI). |
| `trainer.h` / `trainer.cpp` | The trainer core: attach, pointer-chain resolution, worker thread, the five cheats. |
| `addresses.h` | The whole address table, with the decomp evidence for every address and the UNVERIFIED slots. |
| `build.bat` | MSVC build (32-bit). |
| `CMakeLists.txt` | MinGW build (32-bit). |
| `README.md` | This file. |

No compiled binary is committed — build it yourself (above).
