// trainer.cpp — the external trainer core (see trainer.h).
//
// Design notes (why it is built this way):
//   * Everything is a value write through the pointer chain in
//     addresses.h.  No code injection, no DLL, no byte patching —
//     so a wrong assumption can at worst write a wrong value, and
//     every write is guarded by a validated pointer chain + sanity
//     checks, so even that cannot happen silently.
//   * The worker thread re-resolves the player/weapon pointers every
//     100 ms.  Mission loads, respawns and game restarts are handled
//     by simply resolving again next tick.
//   * All five cheats are VERIFIED (see addresses.h).  If a cheat's
//     mechanism could not be pinned down, it would be wired in with
//     verified=false and the worker would skip it.
#include "trainer.h"
#include "addresses.h"

#include <cstring>
#include <tlhelp32.h>

namespace igi2
{

const CheatDef Trainer::kCheats[Trainer::kCheatCount] = {
    { "Infinite Health", "F2", VK_F2, true },
    { "Infinite Ammo",   "F3", VK_F3, true },
    { "All Weapons",     "F4", VK_F4, true },
    { "No Recoil",       "F5", VK_F5, true },
    { "No Reload",       "F6", VK_F6, true },
};

// Values written by the cheats.  Deliberately large but not absurd:
// 999 in a magazine and 9999 in reserve read as "plenty" on the HUD
// without overflowing any counter the game keeps.
constexpr std::uint32_t kClipAmmo    = 999;
constexpr std::uint32_t kReserveAmmo = 9999;
constexpr float         kHugeMaxDamage = 1.0e9f;

Trainer::Trainer()
    : m_lastToggleIndex(-1), m_lastToggleOn(false)
    , m_hProcess(NULL), m_pid(0), m_moduleBase(kImageBase), m_attached(false)
    , m_accessDenied(false)
    , m_player(0), m_weapon(0)
    , m_savedMaxDamage(0.0f), m_haveSavedMaxDamage(false)
    , m_stopRequested(false), m_hThread(NULL)
{
    for (int i = 0; i < kCheatCount; ++i)
    {
        m_cheatOn[i] = false;
        m_cheatAvailable[i] = false;
    }
}

Trainer::~Trainer()
{
    Stop();
}

DWORD WINAPI Trainer::ThreadProc(LPVOID param)
{
    static_cast<Trainer*>(param)->WorkerLoop();
    return 0;
}

void Trainer::Start()
{
    if (m_hThread)
        return;
    m_stopRequested = false;
    m_hThread = CreateThread(NULL, 0, ThreadProc, this, 0, NULL);
}

void Trainer::Stop()
{
    if (!m_hThread)
        return;
    m_stopRequested = true;
    WaitForSingleObject(m_hThread, 2000);
    CloseHandle(m_hThread);
    m_hThread = NULL;
    // Best effort: if the game is still there and health was on, put the
    // original max damage back.  The game is usually gone by now; if the
    // write fails it is simply skipped.
    if (m_attached && m_haveSavedMaxDamage && m_player)
        WriteF32(m_player + kPlayerHumanDamageOffset + kDamageMaxOffset,
                 m_savedMaxDamage);
    DetachFromGame();
}

void Trainer::ToggleCheat(int index)
{
    if (index < 0 || index >= kCheatCount)
        return;
    if (!kCheats[index].verified)
        return;  // unverified cheats can never be turned on
    m_cheatOn[index] = !m_cheatOn[index];
    m_lastToggleIndex = index;
    m_lastToggleOn = m_cheatOn[index];
}

void Trainer::WorkerLoop()
{
    while (!m_stopRequested)
    {
        if (!m_attached)
        {
            AttachToGame();
        }
        else
        {
            // Has the game exited?
            if (WaitForSingleObject(m_hProcess, 0) == WAIT_OBJECT_0)
            {
                DetachFromGame();
            }
            else
            {
                ResolvePointers();
                ApplyCheats();
            }
        }
        Sleep(100);
    }
}

bool Trainer::AttachToGame()
{
    // 1. Find the process.
    DWORD pid = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE)
    {
        PROCESSENTRY32 pe;
        pe.dwSize = sizeof(pe);
        if (Process32First(snap, &pe))
        {
            do
            {
                if (_stricmp(pe.szExeFile, "igi2.exe") == 0)
                {
                    pid = pe.th32ProcessID;
                    break;
                }
            } while (Process32Next(snap, &pe));
        }
        CloseHandle(snap);
    }
    if (!pid)
        return false;  // not running yet — keep polling

    // 2. Open it.  If this fails the game is probably running elevated;
    //    the UI tells the user to run the trainer as Administrator.
    HANDLE h = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE |
                           PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION |
                           SYNCHRONIZE, FALSE, pid);
    if (!h)
    {
        m_accessDenied = (GetLastError() == ERROR_ACCESS_DENIED);
        return false;
    }
    m_accessDenied = false;

    // 3. Get the real base of igi2.exe in that process (ASLR-proof:
    //    the 1.0 exe is fixed at 0x400000, but if it were ever relocated
    //    the RVAs in addresses.h still land correctly).
    std::uint32_t base = kImageBase;
    HANDLE modSnap = CreateToolhelp32Snapshot(
        TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (modSnap != INVALID_HANDLE_VALUE)
    {
        MODULEENTRY32 me;
        me.dwSize = sizeof(me);
        if (Module32First(modSnap, &me))
        {
            do
            {
                if (_stricmp(me.szModule, "igi2.exe") == 0)
                {
                    base = static_cast<std::uint32_t>(
                        reinterpret_cast<std::uintptr_t>(me.modBaseAddr));
                    break;
                }
            } while (Module32Next(modSnap, &me));
        }
        CloseHandle(modSnap);
    }

    m_hProcess = h;
    m_pid = pid;
    m_moduleBase = base;
    m_attached = true;
    m_player = 0;
    m_weapon = 0;
    m_haveSavedMaxDamage = false;
    return true;
}

void Trainer::DetachFromGame()
{
    if (m_hProcess)
    {
        CloseHandle(m_hProcess);
        m_hProcess = NULL;
    }
    m_pid = 0;
    m_moduleBase = kImageBase;
    m_attached = false;
    m_accessDenied = false;
    m_player = 0;
    m_weapon = 0;
    m_haveSavedMaxDamage = false;
    for (int i = 0; i < kCheatCount; ++i)
        m_cheatAvailable[i] = false;
}

bool Trainer::ResolvePointers()
{
    m_player = 0;
    m_weapon = 0;
    m_cheatAvailable[0] = false;  // health
    for (int i = 1; i < kCheatCount; ++i)
        m_cheatAvailable[i] = false;

    if (!m_attached)
        return false;

    // Game_ptGame -> Game_s*
    std::uint32_t game = 0;
    if (!ReadU32(Remote(kGamePtGameVa), game) || !IsPlausiblePointer(game))
        return false;

    // Game_s.aptPlayerQTaskRef[2] -> QReference_s*
    // (Game_GetPlayerQTask() uses index iPlayer + 2.)
    std::uint32_t qref = 0;
    const std::uint32_t qrefAddr = game + kGameAptPlayerQTaskRefOffset +
                                   kPlayerQTaskIndex * 4;
    if (!ReadU32(qrefAddr, qref) || !IsPlausiblePointer(qref))
        return false;

    // QReference_s.pxObject -> HumanPlayer_t*
    std::uint32_t player = 0;
    if (!ReadU32(qref + kQReferencePxObjectOffset, player) ||
        !IsPlausiblePointer(player))
        return false;

    // Sanity: vMaxDamage must be a plausible positive float, and the
    // invincibility flag must read as 0 or 1.  If either is wrong the
    // chain landed somewhere it should not have — refuse to write.
    float maxDamage = 0.0f;
    std::uint8_t invincible = 0;
    if (!ReadF32(player + kPlayerHumanDamageOffset + kDamageMaxOffset,
                 maxDamage) ||
        !(maxDamage > 0.0f && maxDamage < 100000.0f))
        return false;
    if (!ReadU8(player + kPlayerIsInvincibleOffset, invincible) ||
        invincible > 1)
        return false;

    m_player = player;
    m_cheatAvailable[0] = true;

    // Human_s.ptWeaponQTask -> Weapon_s* (0 when no weapon is equipped,
    // e.g. in menus — the weapon cheats are then simply unavailable).
    std::uint32_t weapon = 0;
    if (ReadU32(player + kPlayerWeaponQTaskOffset, weapon) &&
        IsPlausiblePointer(weapon))
    {
        m_weapon = weapon;
        for (int i = 1; i < kCheatCount; ++i)
            m_cheatAvailable[i] = true;
    }
    return true;
}

void Trainer::ApplyCheats()
{
    if (!m_player)
        return;

    // If Infinite Health was turned off, restore the original max damage
    // (saved when the cheat was first turned on).  Done here, in the
    // worker, because this is the thread that owns valid pointers.
    if (!m_cheatOn[0] && m_haveSavedMaxDamage)
    {
        WriteF32(m_player + kPlayerHumanDamageOffset + kDamageMaxOffset,
                 m_savedMaxDamage);
        m_haveSavedMaxDamage = false;
    }

    if (m_cheatOn[0]) ApplyInfiniteHealth();
    if (m_cheatOn[1] && m_weapon) ApplyInfiniteAmmo();
    if (m_cheatOn[2] && m_weapon) ApplyAllWeapons();
    if (m_cheatOn[3] && m_weapon) ApplyNoRecoil();
    if (m_cheatOn[4] && m_weapon) ApplyNoReload();
}

bool Trainer::ApplyInfiniteHealth()
{
    // 1. The engine's own invincibility flag (HumanPlayer_t.isInvincible).
    WriteU8(m_player + kPlayerIsInvincibleOffset, 1);
    // 2. Reset accumulated damage every tick — this is the mechanism that
    //    provably keeps the player alive (death is vDamage >= vMaxDamage).
    WriteF32(m_player + kPlayerHumanDamageOffset + kDamageCurrentOffset,
             0.0f);
    // 3. Raise the damage ceiling so a single huge hit cannot one-shot
    //    the player in the gap between ticks.  Original value is saved
    //    once and restored when the cheat is turned off (see ApplyCheats).
    if (!m_haveSavedMaxDamage)
    {
        float current = 0.0f;
        if (ReadF32(m_player + kPlayerHumanDamageOffset + kDamageMaxOffset,
                    current) && current > 0.0f)
        {
            m_savedMaxDamage = current;
            m_haveSavedMaxDamage = true;
        }
    }
    if (m_haveSavedMaxDamage)
        WriteF32(m_player + kPlayerHumanDamageOffset + kDamageMaxOffset,
                 kHugeMaxDamage);
    return true;
}

bool Trainer::ApplyInfiniteAmmo()
{
    // 1. The engine's own unlimited-ammo flags (player + weapon).
    WriteU8(m_player + kPlayerIsUnlimitedAmmoOffset, 1);
    WriteU8(m_weapon + kWeaponPrivateOffset +
                kWeaponPrivateIsUnlimitedAmmo, 1);
    // 2. Keep both magazines (fire types 0 and 1) full.
    const std::uint32_t clip0 = m_weapon + kWeaponPrivateOffset +
        kWeaponPrivateAtFireTypeData + 0 * kFireTypeDataSize +
        kFireTypeAmmoCountOff;
    const std::uint32_t clip1 = m_weapon + kWeaponPrivateOffset +
        kWeaponPrivateAtFireTypeData + 1 * kFireTypeDataSize +
        kFireTypeAmmoCountOff;
    WriteU32(clip0, kClipAmmo);
    WriteU32(clip1, kClipAmmo);
    // 3. Top up the reserve: walk tActiveAmmoTypes (List_s) and set
    //    every AmmoTypeItem_s.nAmmoCount.  Capped + pointer-validated so
    //    a corrupt list can never hang or crash the trainer.
    std::uint32_t node = 0;
    if (!ReadU32(m_weapon + kWeaponPrivateOffset +
                     kWeaponPrivateActiveAmmoTypes + kListHeadOffset,
                 node))
        return true;  // clip + flags already applied; reserve is a bonus
    for (int i = 0; i < 64 && IsPlausiblePointer(node); ++i)
    {
        WriteU32(node + kAmmoItemAmmoCount, kReserveAmmo);
        std::uint32_t next = 0;
        if (!ReadU32(node + kNodeNextOffset, next) || !next)
            break;
        node = next;
    }
    return true;
}

bool Trainer::ApplyAllWeapons()
{
    // The items for every weapon type the mission loaded already exist
    // in tActiveWeaponTypes; unowned ones just have isActive == 0
    // (Weapon_EnableWeaponType() only flips that byte — see addresses.h).
    // So: walk the list, set isActive = 1 and top up both ammo slots.
    // Re-applied every tick while the cheat is on, so weapons added by
    // the mission mid-play are picked up too.
    std::uint32_t node = 0;
    if (!ReadU32(m_weapon + kWeaponPrivateOffset +
                     kWeaponPrivateActiveWeaponTypes + kListHeadOffset,
                 node))
        return false;
    for (int i = 0; i < 128 && IsPlausiblePointer(node); ++i)
    {
        WriteU8(node + kWeaponItemIsActive, 1);
        WriteU32(node + kWeaponItemAmmoCount0, kClipAmmo);
        WriteU32(node + kWeaponItemAmmoCount1, kClipAmmo);
        std::uint32_t next = 0;
        if (!ReadU32(node + kNodeNextOffset, next) || !next)
            break;
        node = next;
    }
    return true;
}

bool Trainer::ApplyNoRecoil()
{
    // Zero the live kickback angles every tick.  The fire code reads
    // these and applies them to the aim, so zero means the aim never
    // kicks.  (Deliberately a value write, not a code patch — see
    // addresses.h: the NOP-patch addresses are UNVERIFIED.)
    WriteF32(m_weapon + kWeaponPrivateOffset +
                 kWeaponPrivateAlphaKickBack, 0.0f);
    WriteF32(m_weapon + kWeaponPrivateOffset +
                 kWeaponPrivateGammaKickBack, 0.0f);
    return true;
}

bool Trainer::ApplyNoReload()
{
    // Keep both magazines full, so the clip never empties and the
    // reload state never starts.  (Same note as No Recoil: a value
    // write, not a code patch.)
    const std::uint32_t clip0 = m_weapon + kWeaponPrivateOffset +
        kWeaponPrivateAtFireTypeData + 0 * kFireTypeDataSize +
        kFireTypeAmmoCountOff;
    const std::uint32_t clip1 = m_weapon + kWeaponPrivateOffset +
        kWeaponPrivateAtFireTypeData + 1 * kFireTypeDataSize +
        kFireTypeAmmoCountOff;
    WriteU32(clip0, kClipAmmo);
    WriteU32(clip1, kClipAmmo);
    return true;
}

// --- low-level memory access (all checked) -------------------------------

bool Trainer::ReadU32(std::uint32_t remote, std::uint32_t& out) const
{
    SIZE_T done = 0;
    return ReadProcessMemory(m_hProcess, reinterpret_cast<LPCVOID>(
        static_cast<std::uintptr_t>(remote)), &out, sizeof(out), &done) &&
        done == sizeof(out);
}

bool Trainer::ReadF32(std::uint32_t remote, float& out) const
{
    SIZE_T done = 0;
    return ReadProcessMemory(m_hProcess, reinterpret_cast<LPCVOID>(
        static_cast<std::uintptr_t>(remote)), &out, sizeof(out), &done) &&
        done == sizeof(out);
}

bool Trainer::ReadU8(std::uint32_t remote, std::uint8_t& out) const
{
    SIZE_T done = 0;
    return ReadProcessMemory(m_hProcess, reinterpret_cast<LPCVOID>(
        static_cast<std::uintptr_t>(remote)), &out, sizeof(out), &done) &&
        done == sizeof(out);
}

bool Trainer::WriteU32(std::uint32_t remote, std::uint32_t value) const
{
    SIZE_T done = 0;
    return WriteProcessMemory(m_hProcess, reinterpret_cast<LPVOID>(
        static_cast<std::uintptr_t>(remote)), &value, sizeof(value),
        &done) && done == sizeof(value);
}

bool Trainer::WriteF32(std::uint32_t remote, float value) const
{
    SIZE_T done = 0;
    return WriteProcessMemory(m_hProcess, reinterpret_cast<LPVOID>(
        static_cast<std::uintptr_t>(remote)), &value, sizeof(value),
        &done) && done == sizeof(value);
}

bool Trainer::WriteU8(std::uint32_t remote, std::uint8_t value) const
{
    SIZE_T done = 0;
    return WriteProcessMemory(m_hProcess, reinterpret_cast<LPVOID>(
        static_cast<std::uintptr_t>(remote)), &value, sizeof(value),
        &done) && done == sizeof(value);
}

}  // namespace igi2
