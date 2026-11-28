// addresses.h — IGI 2: Covert Strike (retail igi2.exe) cheat addresses.
//
// HOW THESE WERE FOUND
//   Every address below comes from ShahriyarB/igi2-decomp, the C reconstruction
//   of the retail 1.0 exe (built from the retail exe + its build PDBs).
//   The decomp records every named global at its retail virtual address
//   (include/generated/igi2_globals.h:  #define Name (*(type *)IGI2_ADDR(0xVA)))
//   and every struct field offset (include/generated/igi2_types.h: _Static_assert
//   on offsetof()).  The evidence for each address is cited in the comment
//   above it: the decomp symbol, the file and the line.
//
//   Two rules were followed throughout:
//     1. No address was invented.  If the decomp could not pin an address
//        down, the cheat that needs it is marked UNVERIFIED below and the
//        trainer refuses to write to it (see the `verified` field in
//        trainer.h).
//     2. The trainer never writes to a raw address.  It resolves a pointer
//        chain from the single static global Game_ptGame, validates every
//        hop (non-null, readable, sane value), and only then writes.
//        A failed hop means "cheat unavailable", never a crash.
//
// VERSION-AGNOSTIC
//   The trainer does not care which retail exe version it is attached
//   to.  It finds Game_ptGame two ways:
//     1. Fast path — the known 1.0 address below (kGamePtGameVa).
//     2. Discovery — if the fast path fails, it scans the loaded exe
//        image for the instructions that load Game_ptGame
//        (mov reg,[addr32] / mov eax,moffs32 — see the pattern
//        constants below) and validates each candidate with the same
//        chain + sanity checks.  The first candidate that passes is
//        used.  The scan only READS; nothing is written until a
//        candidate passes validation.
//   The ONE assumption: the STRUCT offsets below (+232/+8 for the
//   player chain, +1020/+1024 damage, +3350/+3351 flags, +1320
//   weapon, and the Weapon_s offsets) are the same across versions.
//   Struct layouts rarely change between patches, but if a version
//   moved a field, the offsets would need a per-version table and
//   the scan would fail its sanity checks (safely — nothing written).
//   The 1.3 / scan path is UNPROVEN until it is tested against a real
//   1.3 exe; the 1.0 fast path is the verified one.
//
// IMAGE BASE
//   Retail igi2.exe builds are based at 0x400000 and have no ASLR
//   (a 2003 exe).  The trainer still does the right thing if the module
//   is ever relocated: it reads the real base of igi2.exe in the target
//   process (Toolhelp32 module snapshot) and adds RVA = VA - 0x400000
//   to it.  All VAs below are given as absolute virtual addresses for
//   the 1.0 exe; the code converts them with Addr::Rva().
//
#pragma once

#include <cstdint>

namespace igi2
{

// ---------------------------------------------------------------------------
// Image
// ---------------------------------------------------------------------------
constexpr std::uint32_t kImageBase = 0x400000;   // retail 1.0 exe image base

// ---------------------------------------------------------------------------
// Static global: pointer to the Game object.
//   VERIFIED — decomp symbol Game_ptGame, include/generated/igi2_globals.h:3890
//     #define Game_ptGame (*(igi2_g_Game_ptGame *)IGI2_ADDR(0x834e218))
// ---------------------------------------------------------------------------
constexpr std::uint32_t kGamePtGameVa = 0x834e218;

// ---------------------------------------------------------------------------
// Discovery scan patterns (trainer.cpp ScanForGamePtGame).
//   The scan looks for the two instruction forms that load a global
//   pointer by absolute address, and reads the addr32 operand as a
//   candidate Game_ptGame.  False matches inside other instructions'
//   immediates are expected — the chain + sanity validation in
//   TryResolvePlayer filters them out.
// ---------------------------------------------------------------------------
constexpr std::uint8_t kScanMovEaxMoffs = 0xA1;  // A1 <addr32>  mov eax, moffs32
constexpr std::uint8_t kScanMovRegMem   = 0x8B;  // 8B <modrm> <addr32>  mov reg, [disp32]
// modrm bytes for mov reg,[disp32]: mod=00, rm=101, reg=0..7.
constexpr std::uint8_t kScanMovModrm[8] = {
    0x05, 0x0D, 0x15, 0x1D, 0x25, 0x2D, 0x35, 0x3D
};

// ---------------------------------------------------------------------------
// Game_s: the active-player QTask reference array.
//   VERIFIED — include/generated/igi2_types.h:27498
//     _Static_assert(offsetof(struct Game_s, aptPlayerQTaskRef) == 224, ...)
//   The player QTask for player 0 is entry [2], NOT [0]:
//     Game_GetPlayerQTask() — src/j/0/game.c:1853
//       v1 = Game_ptGame->aptPlayerQTaskRef[iPlayer + 2];
//       return (struct QTask_s *)v1->pxObject;
//   So the player-0 reference lives at Game_s + 224 + 2*4 = Game_s + 232.
// ---------------------------------------------------------------------------
constexpr std::uint32_t kGameAptPlayerQTaskRefOffset = 224;
constexpr int           kPlayerQTaskIndex            = 2;   // iPlayer(0) + 2

// ---------------------------------------------------------------------------
// QReference_s: the indirection between the Game and the player object.
//   VERIFIED — include/generated/igi2_types.h:5981
//     struct QReference_s { struct QReference_s *ptNext;     // +0
//                           struct QReference_s *ptPrev;     // +4
//                           void *pxObject;                  // +8  <- the object
//                         };
//   Game_GetPlayerQTask() returns v1->pxObject, which IS the HumanPlayer_t*
//   (the player object is a QTask; HumanPlayer_HandleDamage() casts a
//   QTask* straight to HumanPlayer_t* — src/j/0/human/humanplayer.c:21052).
// ---------------------------------------------------------------------------
constexpr std::uint32_t kQReferencePxObjectOffset = 8;

// ---------------------------------------------------------------------------
// HumanPlayer_t (the player, "Jones") — sizeof 3544.
//   VERIFIED — include/generated/igi2_types.h:27347
//     _Static_assert(sizeof(struct HumanPlayer_t) == 3544, ...)
// ---------------------------------------------------------------------------

// tHuman (struct Human_s) at offset 0.
//   VERIFIED — include/generated/igi2_types.h:27348
//     _Static_assert(offsetof(struct HumanPlayer_t, tHuman) == 0, ...)

// Human_s.tHumanDamage at offset 1020 inside Human_s.
//   VERIFIED — include/generated/igi2_types.h:26995
//     _Static_assert(offsetof(struct Human_s, tHumanDamage) == 1020, ...)
// HumanDamage_t: vDamage at +0, vMaxDamage at +4 (floats).
//   VERIFIED — include/generated/igi2_types.h:19613-19614
//     _Static_assert(offsetof(struct HumanDamage_t, vDamage) == 0, ...)
//     _Static_assert(offsetof(struct HumanDamage_t, vMaxDamage) == 4, ...)
//   Damage accumulates in vDamage (HumanPlayer_HandleDamage():
//   src/j/0/human/humanplayer.c:22039 —
//     ptHumanPlayer->tHuman.tHumanDamage.vDamage = vHitDamage * ... + vDamage)
//   and death is vDamage reaching vMaxDamage (proven by the AI kill path:
//   src/j/0/humanai/humanai.c:10970 —
//     ptHumanAIa->tHumanDamage.vDamage = ptHumanAIa->tHumanDamage.vMaxDamage + 1.0).
//   So: player + 1020 = current accumulated damage, player + 1024 = max.
//   Infinite Health = keep vDamage at 0 (and raise vMaxDamage while on).
constexpr std::uint32_t kPlayerHumanDamageOffset = 1020;  // Human_s.tHumanDamage
constexpr std::uint32_t kDamageCurrentOffset     = 0;     // HumanDamage_t.vDamage
constexpr std::uint32_t kDamageMaxOffset         = 4;     // HumanDamage_t.vMaxDamage

// isInvincible / isUnlimitedAmmo — engine-recognised player properties.
//   VERIFIED — include/generated/igi2_types.h:27408-27409
//     _Static_assert(offsetof(struct HumanPlayer_t, isInvincible) == 3350, ...)
//     _Static_assert(offsetof(struct HumanPlayer_t, isUnlimitedAmmo) == 3351, ...)
//   They are also registered as serialisable HumanPlayer parameters
//   (src/j/0/human/humanplayer.c:25503-25510 — "isInvincible" 0xD1E,
//   "isUnlimitedAmmo" 0xD1F), i.e. the engine itself reads/writes them
//   (mission scripts set them; the save system persists them).
//   NOTE: no C code in the decomp reads ->isInvincible by name, so the
//   trainer does NOT rely on the flag alone — Infinite Health also resets
//   vDamage and raises vMaxDamage (both directly verified mechanisms).
constexpr std::uint32_t kPlayerIsInvincibleOffset    = 3350;  // char (bool)
constexpr std::uint32_t kPlayerIsUnlimitedAmmoOffset = 3351;  // char (bool)

// Human_s.ptWeaponQTask at offset 1320 — the player's active weapon object.
//   VERIFIED — include/generated/igi2_types.h:27004
//     _Static_assert(offsetof(struct Human_s, ptWeaponQTask) == 1320, ...)
//   The QTask pointer IS the Weapon_s* (Weapon_s begins with a QTask_s:
//   include/generated/igi2_types.h:8212 — struct Weapon_s { QTask_s tQTask; ... }).
constexpr std::uint32_t kPlayerWeaponQTaskOffset = 1320;

// ---------------------------------------------------------------------------
// Weapon_s (the active weapon object) — sizeof 684.
//   VERIFIED — include/generated/igi2_types.h:20297
//     _Static_assert(sizeof(struct Weapon_s) == 684, ...)
//   tPrivate (__anon_1b65, the weapon's private state) at offset 40.
//   VERIFIED — include/generated/igi2_types.h:20299
//     _Static_assert(offsetof(struct Weapon_s, tPrivate) == 40, ...)
// ---------------------------------------------------------------------------
constexpr std::uint32_t kWeaponPrivateOffset = 40;

// __anon_1b65 (Weapon_s.tPrivate) field offsets — all VERIFIED by
// _Static_assert in include/generated/igi2_types.h:
//   isUnlimitedAmmo   == 20   (line 20270)
//   vKickBackDamping  == 36   (line 20274)
//   vCrossHairDamping == 40   (line 20275)
//   vAlphaKickBack    == 44   (line 20276)   <- recoil, horizontal
//   vGammaKickBack    == 48   (line 20277)   <- recoil, vertical
//   atFireTypeData    == 64   (line 20281)
//   tActiveWeaponTypes == 136 (line 20285)  <- List_s of WeaponTypeItem_s
//   tActiveAmmoTypes   == 148 (line 20286)  <- List_s of AmmoTypeItem_s
// Recoil: the fire code reads vAlphaKickBack/vGammaKickBack and applies
// them to the aim (src/j/0/weapons/weapon.c:980-981, 1020-1021), and
// Weapon_SetKickBack() writes them into the weapon (weapon.c:1811-1820).
// Zeroing them every tick = the aim never kicks = no recoil.
constexpr std::uint32_t kWeaponPrivateIsUnlimitedAmmo = 20;
constexpr std::uint32_t kWeaponPrivateAlphaKickBack    = 44;  // float
constexpr std::uint32_t kWeaponPrivateGammaKickBack    = 48;  // float
constexpr std::uint32_t kWeaponPrivateAtFireTypeData   = 64;
constexpr std::uint32_t kWeaponPrivateActiveWeaponTypes = 136; // List_s
constexpr std::uint32_t kWeaponPrivateActiveAmmoTypes   = 148; // List_s

// WeaponFireTypeData_s — sizeof 28, nAmmoCount (the magazine / clip) at +20.
//   VERIFIED — include/generated/igi2_types.h:20256, 20262
//     _Static_assert(sizeof(struct WeaponFireTypeData_s) == 28, ...)
//     _Static_assert(offsetof(struct WeaponFireTypeData_s, nAmmoCount) == 20, ...)
//   atFireTypeData[0] is fire type 0 (primary), [1] is fire type 1.
//   Firing decrements the clip; the reload state starts when it hits 0
//   (src/j/0/weapons/weapon.c:1006, 1184, 1266).  Keeping the clip full
//   therefore also means the weapon never reloads.
constexpr std::uint32_t kFireTypeDataSize      = 28;
constexpr std::uint32_t kFireTypeAmmoCountOff  = 20;

// ---------------------------------------------------------------------------
// List_s / Node_s — the engine's doubly-linked lists.
//   VERIFIED — include/generated/igi2_types.h:8032 (List_s), 7165 (Node_s)
//     struct List_s { Node_s *ptHead; Node_s *ptMiddle; Node_s *ptTail; };
//     struct Node_s { Node_s *ptNext; Node_s *ptPrev; };
// ---------------------------------------------------------------------------
constexpr std::uint32_t kListHeadOffset = 0;
constexpr std::uint32_t kNodeNextOffset = 0;

// ---------------------------------------------------------------------------
// WeaponTypeItem_s — one owned weapon type (32 bytes), a node in
// tActiveWeaponTypes.  The items for EVERY weapon type the mission loaded
// already exist in this list; unowned ones just have isActive == 0.
// (Proven by Weapon_EnableWeaponType(): src/j/0/weapons/weapon.c:2876 —
//  it looks the item up with Weapon_GetWeaponTypeItemFromWeaponType() and
//  only flips isActive = 1; it never creates an item.  The mission scripts
//  hand weapons out the same way via Human_AddWeaponCB() —
//  src/j/0/human/human.c:98.)
//   VERIFIED — include/generated/igi2_types.h:19676-19682
//     sizeof == 32; anFireTypeAmmoCount == 8 ([0] +8, [1] +12);
//     ptWeaponType == 16; eWeaponTypeID == 20; isActive == 28.
//   All Weapons = walk the list, set isActive = 1 and top up both
//   anFireTypeAmmoCount slots on every node.  No allocation, no function
//   calls — pure data writes, so it cannot crash the game.
// ---------------------------------------------------------------------------
constexpr std::uint32_t kWeaponItemAmmoCount0 = 8;   // long anFireTypeAmmoCount[0]
constexpr std::uint32_t kWeaponItemAmmoCount1 = 12;  // long anFireTypeAmmoCount[1]
constexpr std::uint32_t kWeaponItemIsActive   = 28;  // char

// ---------------------------------------------------------------------------
// AmmoTypeItem_s — one ammo type's reserve count (24 bytes), a node in
// tActiveAmmoTypes.  The fire code decrements this when firing
// (src/j/0/weapons/weapon.c:1006, 1184, 1266) and clamps the rounds fired
// to it (weapon.c:923-924), so a zero reserve means the gun will not fire.
//   VERIFIED — include/generated/igi2_types.h:20336-20340
//     sizeof == 24; nAmmoCount == 8; nAmmoLimit == 12.
// ---------------------------------------------------------------------------
constexpr std::uint32_t kAmmoItemAmmoCount = 8;  // long nAmmoCount

// ---------------------------------------------------------------------------
// Reference only — the global weapon-type table (NOT needed by any cheat,
// but useful if you ever want to enumerate weapon types by ID).
//   VERIFIED — include/generated/igi2_globals.h:5470
//     #define WeaponType_aptWeaponTypeByIDCache
//             (*(igi2_g_WeaponType_aptWeaponTypeByIDCache *)IGI2_ADDR(0x729338))
//     typedef struct WeaponType_s *igi2_g_WeaponType_aptWeaponTypeByIDCache[100];
//   (igi2_globals.h:2317).  100 slots, indexed by weapon-type ID.
// ---------------------------------------------------------------------------
constexpr std::uint32_t kWeaponTypeByIdCacheVa = 0x729338;

// ---------------------------------------------------------------------------
// UNVERIFIED — byte-patch targets (No Recoil / No Reload as NOP patches).
//   The value-freeze cheats above achieve the same effect without touching
//   code, so the trainer does not patch any bytes.  These slots are kept
//   for the record, and for anyone who wants to implement the classic
//   NOP-patch variant.  DO NOT fill them in from a guess: the decomp gives
//   function NAMES but not their code addresses, so a patch address can
//   only be pinned down from the 1.0 exe itself (disassemble it, or find
//   the instruction in Cheat Engine — see README.md "Confirming an address").
//   Candidate functions to look at (names only, addresses unknown):
//     - recoil:  the fire path that applies vAlphaKickBack/vGammaKickBack
//                (src/j/0/weapons/weapon.c, around lines 980-1021) and
//                Weapon_SetKickBack() (weapon.c:1811).
//     - reload:  HumanPlayer_RunActionReload() (igi2_protos.h:4027) and
//                Weapon_Reload() (igi2_protos.h:9372); the clip decrement
//                is in src/j/0/weapons/weapon.c:1006, 1184, 1266.
//   Until those instruction addresses are confirmed in the 1.0 exe, the
//   trainer ships with these as 0 (disabled) and the UI shows the
//   byte-patch variant as UNVERIFIED.
// ---------------------------------------------------------------------------
constexpr std::uint32_t kPatchRecoilVa = 0;  // UNVERIFIED — do not use
constexpr std::uint32_t kPatchReloadVa = 0;  // UNVERIFIED — do not use

// ---------------------------------------------------------------------------
// Small helper: turn a retail VA into an RVA (for the relocated-base case).
// ---------------------------------------------------------------------------
inline std::uint32_t Rva(std::uint32_t va) { return va - kImageBase; }

}  // namespace igi2
