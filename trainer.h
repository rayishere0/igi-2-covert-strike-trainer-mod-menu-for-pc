// trainer.h — the external trainer core.
//
// The trainer attaches to a running igi2.exe and drives the five cheats
// by writing to the game's memory.  It never injects code and never
// patches the exe's instructions: every cheat is a value write (a flag,
// a float, a counter) reached through the pointer chain documented in
// addresses.h.  If any hop of the chain fails to resolve, that cheat
// reports "unavailable" and nothing is written — a bad address can never
// crash the game or the trainer.
//
// Version-agnostic: the player pointer (Game_ptGame) is found by a fast
// path first (the known 1.0 address) and, if that fails, by a runtime
// scan of the exe's memory for the instructions that load it (see
// ScanForGamePtGame).  Either way the chain is validated before anything
// is written.  The exe version is detected for display only — the
// trainer never gates on it.  See addresses.h for the one assumption
// this rests on (the struct offsets are the same across versions).
//
// Threading: the UI thread owns the window and the hotkeys.  A single
// worker thread wakes every 100 ms, (re)attaches to the game if needed,
// (re)resolves the player/weapon pointers, and applies the enabled cheats.
// Re-resolving every tick is deliberate: it survives mission loads,
// respawns and the game being restarted while the trainer is open.
//
#pragma once

#include <cstdint>
#include <windows.h>

#include "addresses.h"

namespace igi2
{

// One cheat.  `verified` is false only for cheats whose mechanism the
// decomp could not pin down — the trainer then refuses to touch them
// (see addresses.h: the byte-patch slots).  All five cheats shipped here
// are verified; the flag exists so a future unverified cheat cannot be
// wired in by accident.
struct CheatDef
{
    const char* name;        // "Infinite Health" — shown in the UI
    const char* keyLabel;    // "F2"
    unsigned int vk;         // VK_F2 .. VK_F6
    bool        verified;    // false => never write, UI shows UNVERIFIED
};

class Trainer
{
public:
    static constexpr int kCheatCount = 5;
    static const CheatDef kCheats[kCheatCount];

    Trainer();
    ~Trainer();

    Trainer(const Trainer&) = delete;
    Trainer& operator=(const Trainer&) = delete;

    // Worker thread control.
    void Start();
    void Stop();

    // Cheat state (called from the UI thread on a hotkey).
    void ToggleCheat(int index);
    bool IsCheatOn(int index) const { return m_cheatOn[index]; }
    bool IsCheatAvailable(int index) const { return m_cheatAvailable[index]; }

    // Game state (read by the UI thread for the status line).
    bool IsGameAttached() const { return m_attached; }
    bool IsAccessDenied() const { return m_accessDenied; }
    std::uint32_t GamePid() const { return m_pid; }

    // The exe version as read from igi2.exe's version resource
    // ("" when unknown).  Display only — the trainer never gates on it.
    const char* GameVersion() const { return m_version; }
    // True when Game_ptGame was found by the runtime scan rather than
    // the known 1.0 address (diagnostics; the UI does not show it).
    bool GamePtGameDiscovered() const { return m_discovered; }

    // The worker thread sets this when a cheat is toggled so the UI can
    // flash the notification bar.  The UI clears it after drawing.
    // (A plain volatile is enough: one writer, one reader, no torn reads
    //  on x86 for an int-sized value.)
    volatile int m_lastToggleIndex;   // -1 = none
    volatile bool m_lastToggleOn;

private:
    static DWORD WINAPI ThreadProc(LPVOID param);

    void WorkerLoop();
    bool AttachToGame();     // find igi2.exe, open it, get its module base
    void DetachFromGame();   // close the handle, clear cached pointers
    bool ResolvePointers();  // Game -> player -> weapon; validates each hop
    void ApplyCheats();      // write the enabled cheats (called each tick)

    // Walk Game_ptGame -> Game -> player -> weapon, validating every hop.
    // gamePtGameAddr is the RUNTIME address of the Game_ptGame variable.
    // Sets m_player/m_weapon/m_cheatAvailable on success only.
    bool TryResolvePlayer(std::uint32_t gamePtGameAddr);
    // Scan the exe image for the instructions that load Game_ptGame
    // (mov reg,[addr32] / mov eax,moffs32).  Returns the first candidate
    // runtime address that passes TryResolvePlayer, or 0.  Reads only;
    // runs once per attach, only when the fast path fails.
    std::uint32_t ScanForGamePtGame();

    // One cheat's write.  Each returns false (and marks the cheat
    // unavailable) if any read/write in it fails.
    bool ApplyInfiniteHealth();
    bool ApplyInfiniteAmmo();
    bool ApplyAllWeapons();
    bool ApplyNoRecoil();
    bool ApplyNoReload();

    // Low-level helpers — all bounds/return checked, never throw.
    bool ReadU32(std::uint32_t remote, std::uint32_t& out) const;
    bool ReadF32(std::uint32_t remote, float& out) const;
    bool ReadU8(std::uint32_t remote, std::uint8_t& out) const;
    bool WriteU32(std::uint32_t remote, std::uint32_t value) const;
    bool WriteF32(std::uint32_t remote, float value) const;
    bool WriteU8(std::uint32_t remote, std::uint8_t value) const;
    // A pointer is only followed if it is non-null and inside the
    // 32-bit user address range.  (The game is a 32-bit process.)
    static bool IsPlausiblePointer(std::uint32_t p)
    {
        return p >= 0x10000 && p < 0x80000000;
    }
    // Turn a retail VA into a remote address using the real module base.
    std::uint32_t Remote(std::uint32_t va) const
    {
        return m_moduleBase + Rva(va);
    }

    HANDLE      m_hProcess;        // game process, or NULL
    std::uint32_t m_pid;           // game pid, 0 when detached
    std::uint32_t m_moduleBase;    // igi2.exe base in the game process
    std::uint32_t m_moduleSize;    // igi2.exe image size in that process
    bool        m_attached;
    bool        m_accessDenied;    // OpenProcess failed: run as Administrator

    // The Game_ptGame variable's runtime address (0 = not found yet).
    // Found once per attach (fast path, else the scan) and cached; the
    // chain itself is re-walked every tick from this address.
    std::uint32_t m_gamePtGame;
    bool        m_discovered;      // Game_ptGame came from the scan, not 1.0
    bool        m_scanDone;        // scan already attempted for this attach
    char        m_version[32];     // exe file version, "" when unknown

    // Resolved each tick (0 = not resolved).  Never cached across ticks
    // for longer than one ApplyCheats() pass.
    std::uint32_t m_player;        // HumanPlayer_t*
    std::uint32_t m_weapon;        // Weapon_s* (active weapon object)

    // Original vMaxDamage, saved the first time Infinite Health is turned
    // on so it can be restored when the cheat is turned off.
    float       m_savedMaxDamage;
    bool        m_haveSavedMaxDamage;

    bool        m_cheatOn[kCheatCount];
    bool        m_cheatAvailable[kCheatCount];
    bool        m_stopRequested;
    HANDLE      m_hThread;
};

}  // namespace igi2
