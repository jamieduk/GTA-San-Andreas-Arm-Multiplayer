// GTA: San Andreas (Linux port, sa_modern) multiplayer client mod.
// Loaded with LD_PRELOAD.  Interposes SDL_PollEvent to get a safe per-frame tick on the
// game's main thread, talks to gtamp_server.py, spawns remote CPeds and logs any crash to
// MP/crash.log via the game's own exported symbols (the binary is not stripped).  The game
// binary and its files are untouched.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <arpa/inet.h>
#include <dlfcn.h>
#include <errno.h>
#include <execinfo.h>
#include <fcntl.h>
#include <math.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <ucontext.h>

#include "gtamp_symbols.h"

// ---- game layout constants (aarch64, generated from sa_modern headers) ----
#define OFF_CPED_PLAYERDATA 1400
#define OFF_CPED_HEALTH 1700
#define OFF_CPED_MAXHEALTH 1704
#define OFF_CPED_ARMOUR 1708
#define OFF_CPED_HEADING 1724
#define OFF_CPED_WEAPONSLOTS 1832
#define OFF_CPED_CURRENTWEAPON 2260
#define OFF_CENTITY_MODEL 46
#define SIZE_CWEAPON 32
#define OFF_CWEAPON_TYPE 0
#define OFF_CWEAPON_AMMOCLIP 8
#define OFF_CWEAPON_AMMOTOTAL 12
#define OFF_PLAYERDATA_CLOTHES 8
#define SIZE_CLOTHES 120
#define SIZE_CPED 2424
#define PEDTYPE_CIVMALE 4
#define PED_IDLE 1
#define CHAR_MISSION 2
#define WEAPON_PISTOL 22
#define WEAPON_SLOT_HANDGUN 2
#define MAX_PEERS 32
#define MODEL_BANSHEE 429
#define MODEL_HUNTER 425
#ifndef OFF_HANDLING_DATA_FLAGS
#define OFF_HANDLING_DATA_FLAGS 208
#endif
#define MAX_ACTIVE_FAMILY 4
#define MAX_ACTIVE_ENEMIES 4
// CPickup layout (aarch64, from sa_modern pickups.h): 40 bytes per entry, 620 entries
#define NUMPICKUPS 620
#define SIZE_CPICKUP 40
#define OFF_CPICKUP_MONETARY 16
#define OFF_CPICKUP_COORSX 24
#define OFF_CPICKUP_COORSY 26
#define OFF_CPICKUP_COORSZ 28
#define OFF_CPICKUP_TYPE 36
#define PICKUP_TYPE_PROPERTY_FORSALE 18
#define PICKUP_TYPE_MONEY_PERSIST 19
#define PICKUP_TYPE_ONCE 3
#define PICKUP_TYPE_ONCE_TIMEOUT_SLOW 5
#define OFF_CPED_INTEL 1392
#define OFF_PLAYER_STATE 280
#define OFF_PLAYER_SCORE 240
#define OFF_PLAYER_DISPLAYSCORE 244
#define MAX_GANG 128
#define MAX_ENEMIES 64
#define MAX_HELIS 16
#define MAX_OUT_EVENTS 64
#define MAX_PENDING_DROPS 32
#define PEDTYPE_GANG1 7
#define PEDTYPE_GANG2 8
#define MODEL_BALLAS1 102
#define MODEL_BALLAS2 103
#define MODEL_BALLAS3 104
#define MODEL_FAM1 105
#define MODEL_FAM2 106
#define MODEL_FAM3 107
#define WEAPON_MICRO_UZI 28
#define WEAPON_SHOTGUN 25
#define WEAPON_MP5 29
#define WEAPON_AK47 30
#define WPN_DESERT_EAGLE 24

struct CVector {
    float x, y, z;
};

typedef void *(*fn_FindPlayerPed_t)(int);
typedef CVector (*fn_FindPlayerCoors_t)(int);
typedef float (*fn_FindPlayerHeading_t)(int);
typedef void *(*fn_CPed_new_t)(size_t);
typedef void (*fn_CPed_ctor_t)(void *, unsigned int);
typedef void (*fn_CPed_SetModelIndex_t)(void *, unsigned int);
typedef void (*fn_CPed_Teleport_t)(void *, CVector, unsigned char);
typedef void (*fn_CPed_dtor_t)(void *);
typedef void (*fn_CPed_delete_t)(void *);
typedef void (*fn_CPed_SetPedState_t)(void *, int);
typedef void (*fn_CPed_SetCurrentWeapon_t)(void *, int);
typedef void (*fn_CPed_SetCharCreatedBy_t)(void *, unsigned char);
typedef void *(*fn_CPed_GetPlayerData_t)(void *);
typedef void (*fn_CPlaceable_SetHeading_t)(void *, float);
typedef void (*fn_CWorld_Add_t)(void *);
typedef void (*fn_CWorld_Remove_t)(void *);
typedef void (*fn_CStreaming_RequestModel_t)(int, int);
typedef void (*fn_CStreaming_LoadAllRequestedModels_t)(bool);
typedef bool (*fn_CStreaming_HasModelLoaded_t)(int);
typedef signed char (*fn_PcSave_SaveSlot_t)(void *, signed char);
typedef int (*fn_CPed_GiveWeapon_t)(void *, int, unsigned int, bool);
typedef int (*fn_CPickups_GenerateNewOne_t)(CVector, unsigned int, unsigned char, unsigned int, unsigned int, bool, char *);
typedef int (*fn_CPickups_GenerateNewOne_WeaponType_t)(CVector, int, unsigned char, unsigned int, bool, char *);
typedef CVector *(*fn_CPlaceable_GetPosition_t)(void *);
typedef float (*fn_CWorld_FindGroundZFor3DCoord_t)(float, float, float, bool *, void **);
typedef void (*fn_CRestart_FindClosest_t)(CVector, CVector *, float *);
typedef void (*fn_CPedIntelligence_AddTaskDefault_t)(void *, void *, bool);
typedef void (*fn_CPedIntelligence_ClearTasks_t)(void *, bool, bool);
typedef void *(*fn_CTask_new_t)(size_t);
typedef void (*fn_CTaskComplexKillPedOnFoot_ctor_t)(void *, void *, int, unsigned int, unsigned int, unsigned int, int);
typedef void (*fn_CPed_SetPedType_t)(void *, int);
typedef void *(*fn_CVehicle_new_t)(size_t);
typedef void (*fn_CHeli_ctor_t)(void *, int, unsigned char);
typedef void (*fn_CCivilianPed_ctor_t)(void *, int, unsigned int);
typedef void (*fn_CVehicle_SetVehicleCreatedBy_t)(void *, int);
typedef void (*fn_CPlaceable_SetOrientation_t)(void *, float, float, float);
typedef void (*fn_CPlaceable_SetPosition_t)(void *, const CVector *);
typedef void (*fn_CEntity_SetStatus_t)(void *, int);
typedef void (*fn_CVehicle_SetCarDoorLocks_t)(void *, int);
typedef void (*fn_CPlayerInfo_KillPlayer_t)(void *);
typedef void (*fn_CPlayerInfo_ArrestPlayer_t)(void *);
typedef void (*fn_CGameLogic_ForceDeathRestart_t)(void);
typedef void *(*fn_CWorld_TestSphereAgainstWorld_t)(CVector, float, void *, bool, bool, bool, bool, bool, bool);
typedef void (*fn_CPlayerPed_SetWantedLevel_t)(void *, int);
typedef void (*fn_CPed_FlagToDestroyWhenNextProcessed_t)(void *);
typedef void (*fn_CHeli_dtor_t)(void *);
typedef void *(*fn_FindPlayerVehicle_t)(int, bool);
typedef void *(*fn_CModelInfo_GetModelInfo_t)(int);
typedef void (*fn_CVehicleModelInfo_SetVehicleFreq_t)(void *, int);
typedef void *(*fn_CPad_GetPad_t)(int);
typedef int (*fn_CPad_GetCarGunFired_t)(void *);
typedef void (*fn_CVehicle_FireGuns_t)(void *);
typedef void *(*fn_CTaskSimpleCarSetPedInAsPassenger_ctor_t)(void *, void *, int, void *);
typedef void (*fn_CTaskSimpleCarSetPedInAsPassenger_SetWarping_t)(void *);
typedef unsigned char (*fn_CTaskSimpleCarSetPedInAsPassenger_ProcessPed_t)(void *, void *);
typedef void (*fn_CTaskSimpleCarSetPedInAsPassenger_Delete_t)(void *);
typedef unsigned char (*fn_CTaskSimpleCarExit_ProcessPed_t)(void *, void *);
typedef void (*fn_CTaskSimpleCarExit_ComputeAnimID_t)(void *, int *, int *);
typedef void (*fn_CTaskSimpleCarSetPedOut_ctor_t)(void *, void *, int, unsigned char);
typedef void (*fn_CTaskSimpleCarSetPedOut_SetWarping_t)(void *);
typedef void (*fn_CTaskSimpleCarSetPedOut_ProcessPed_t)(void *, void *);
typedef void (*fn_CTaskSimpleCarSetPedOut_dtor_t)(void *);
typedef int (*fn_CCarEnterExit_ComputeTargetDoorToExit_t)(void *, void *);
typedef void *(*fn_CPtrListDoubleLink_GetHeadPtr_t)(void *);
typedef void *(*fn_CPtrNode_GetPtr_t)(const void *);
typedef void *(*fn_CPtrNode_GetNextPtr_t)(void *);
typedef void (*fn_CPtrNodeDoubleLink_Remove_t)(void *, void *);
typedef void (*fn_CPtrNodeDoubleLink_delete_t)(void *);
typedef void (*fn_CVehicle_delete_t)(void *);
typedef void (*fn_CAutomobile_ctor_t)(void *, int, unsigned char, unsigned char);
typedef void (*fn_CAutomobile_PlaceOnRoadProperly_t)(void *);
typedef void (*fn_CAutomobile_SetModelIndex_t)(void *, unsigned int);
typedef void (*fn_CPed_SetPedPositionInCar_t)(void *);
typedef int (*fn_CVehicle_GetBaseVehicleType_t)(const void *);
typedef int (*fn_CVehicleModelInfo_GetHandlingId_t)(const void *);
typedef int (*fn_CVehicleModelInfo_GetVehicleUpgrade_t)(void *, int);
typedef void (*fn_CVehicleModelInfo_SetVehicleUpgrade_t)(void *, int, int);
typedef int (*fn_CModelInfo_IsVehicleModelType_t)(int);
typedef int (*fn_CVehicle_AddVehicleUpgrade_t)(void *, int);
typedef int16_t *(*fn_CVehicle_GetVehicleUpgradeArray_t)(void *);
typedef void (*fn_CAutomobile_NitrousControl_t)(void *, signed char);
typedef void (*fn_CAutomobile_FixTyre_t)(void *, int);
typedef void *(*fn_cHandlingDataMgr_GetPointer_t)(void *, unsigned char);
struct CNodeAddrPOD { uint16_t Region; uint16_t Index; };
typedef CNodeAddrPOD (*fn_CPathFind_FindNodeClosestToCoors_t)(void *, CVector, unsigned char, float, bool, bool, bool, bool, bool);
typedef void *(*fn_CPathFind_FindNodePointer_t)(void *, CNodeAddrPOD);

static fn_FindPlayerPed_t fn_FindPlayerPed;
static fn_FindPlayerCoors_t fn_FindPlayerCoors;
static fn_FindPlayerHeading_t fn_FindPlayerHeading;
static fn_CPed_new_t fn_CPed_new;
static fn_CPed_ctor_t fn_CPed_ctor;
static fn_CPed_SetModelIndex_t fn_CPed_SetModelIndex;
static fn_CPed_Teleport_t fn_CPed_Teleport;
static fn_CPed_dtor_t fn_CPed_dtor;
static fn_CPed_delete_t fn_CPed_delete;
static fn_CPed_SetPedState_t fn_CPed_SetPedState;
static fn_CPed_SetCurrentWeapon_t fn_CPed_SetCurrentWeapon;
static fn_CPed_SetCharCreatedBy_t fn_CPed_SetCharCreatedBy;
static fn_CPed_GetPlayerData_t fn_CPed_GetPlayerData;
static fn_CPlaceable_SetHeading_t fn_CPlaceable_SetHeading;
static fn_CWorld_Add_t fn_CWorld_Add;
static fn_CWorld_Remove_t fn_CWorld_Remove;
static fn_CStreaming_RequestModel_t fn_CStreaming_RequestModel;
static fn_CStreaming_LoadAllRequestedModels_t fn_CStreaming_LoadAllRequestedModels;
static fn_CStreaming_HasModelLoaded_t fn_CStreaming_HasModelLoaded;
static fn_PcSave_SaveSlot_t fn_PcSave_SaveSlot;
static fn_CPed_GiveWeapon_t fn_CPed_GiveWeapon;
static void *g_pcsave_helper = NULL;
static fn_CPickups_GenerateNewOne_t fn_CPickups_GenerateNewOne;
static fn_CPickups_GenerateNewOne_WeaponType_t fn_CPickups_GenerateNewOne_WeaponType;
static fn_CPlaceable_GetPosition_t fn_CPlaceable_GetPosition;
static fn_CWorld_FindGroundZFor3DCoord_t fn_CWorld_FindGroundZFor3DCoord;
static fn_CRestart_FindClosest_t fn_FindClosestHospital;
static fn_CRestart_FindClosest_t fn_FindClosestPolice;
static fn_CPedIntelligence_AddTaskDefault_t fn_AddTaskDefault;
static fn_CPedIntelligence_ClearTasks_t fn_ClearTasks;
static fn_CTask_new_t fn_CTask_new;
static fn_CTaskComplexKillPedOnFoot_ctor_t fn_KillTask_ctor;
static fn_CPed_SetPedType_t fn_CPed_SetPedType;
static fn_CVehicle_new_t fn_CVehicle_new;
static fn_CHeli_ctor_t fn_CHeli_ctor;
static fn_CCivilianPed_ctor_t fn_CCivilianPed_ctor;
static fn_CVehicle_SetVehicleCreatedBy_t fn_CVehicle_SetVehicleCreatedBy;
static fn_CPlaceable_SetOrientation_t fn_CPlaceable_SetOrientation;
static fn_CPlaceable_SetPosition_t fn_CPlaceable_SetPosition;
static fn_CEntity_SetStatus_t fn_CEntity_SetStatus;
static fn_CVehicle_SetCarDoorLocks_t fn_CVehicle_SetCarDoorLocks;
static fn_CPlayerInfo_KillPlayer_t fn_CPlayerInfo_KillPlayer;
static fn_CPlayerInfo_ArrestPlayer_t fn_CPlayerInfo_ArrestPlayer;
static fn_CGameLogic_ForceDeathRestart_t fn_CGameLogic_ForceDeathRestart;
static fn_CWorld_TestSphereAgainstWorld_t fn_TestSphereAgainstWorld;
static fn_CPlayerPed_SetWantedLevel_t fn_CPlayerPed_SetWantedLevel;
static fn_CPed_FlagToDestroyWhenNextProcessed_t fn_CPed_FlagToDestroyWhenNextProcessed;
static fn_CHeli_dtor_t fn_CHeli_dtor;
static fn_FindPlayerVehicle_t fn_FindPlayerVehicle;
static fn_CModelInfo_GetModelInfo_t fn_CModelInfo_GetModelInfo;
static fn_CVehicleModelInfo_SetVehicleFreq_t fn_CVehicleModelInfo_SetVehicleFreq;
static fn_CPad_GetPad_t fn_CPad_GetPad;
static fn_CPad_GetCarGunFired_t fn_CPad_GetCarGunFired;
static fn_CVehicle_FireGuns_t fn_CVehicle_FirePlaneGuns;
static fn_CVehicle_FireGuns_t fn_CVehicle_FireFixedMachineGuns;
static void **g_ped_pool_ptr_addr = NULL;
static fn_CTaskSimpleCarSetPedInAsPassenger_ctor_t fn_SetInPassengerCtor;
static fn_CTaskSimpleCarSetPedInAsPassenger_SetWarping_t fn_SetInPassengerWarp;
static fn_CTaskSimpleCarSetPedInAsPassenger_ProcessPed_t fn_SetInPassengerProcess;
static fn_CTaskSimpleCarSetPedInAsPassenger_Delete_t fn_SetInPassengerDelete;
static fn_CTaskSimpleCarExit_ProcessPed_t g_orig_CarGetOut_ProcessPed;
static fn_CTaskSimpleCarExit_ProcessPed_t g_orig_CarJumpOut_ProcessPed;
static fn_CTaskSimpleCarExit_ComputeAnimID_t fn_CarGetOut_ComputeAnimID;
static fn_CTaskSimpleCarExit_ComputeAnimID_t fn_CarJumpOut_ComputeAnimID;
static fn_CTaskSimpleCarSetPedOut_ctor_t fn_SetPedOutCtor;
static fn_CTaskSimpleCarSetPedOut_SetWarping_t fn_SetPedOutWarp;
static fn_CTaskSimpleCarSetPedOut_ProcessPed_t fn_SetPedOutProcess;
static fn_CTaskSimpleCarSetPedOut_dtor_t fn_SetPedOutDtor;
static fn_CCarEnterExit_ComputeTargetDoorToExit_t fn_ComputeTargetDoorToExit;
static fn_CPtrListDoubleLink_GetHeadPtr_t fn_ListGetHeadPtr;
static fn_CPtrNode_GetPtr_t fn_NodeGetPtr;
static fn_CPtrNode_GetNextPtr_t fn_NodeGetNextPtr;
static fn_CPtrNodeDoubleLink_Remove_t fn_NodeRemove;
static fn_CPtrNodeDoubleLink_delete_t fn_NodeDelete;
static void *g_moving_list_addr = NULL;
static void *g_anim_assoc_groups_addr = NULL;
static int *g_num_anim_assoc_defs = NULL;
static uintptr_t g_cplaceable_vptr = 0;
static uint16_t *g_car_groups = NULL;
static int16_t *g_num_car_groups = NULL;
static int16_t *g_appropriate_loaded_cars = NULL;
static fn_CVehicle_delete_t fn_CVehicle_delete;
static fn_CAutomobile_ctor_t fn_CAutomobile_ctor;
static fn_CAutomobile_PlaceOnRoadProperly_t fn_CAutomobile_PlaceOnRoadProperly;
static fn_CAutomobile_SetModelIndex_t fn_CAutomobile_SetModelIndex;
static fn_CPed_SetPedPositionInCar_t fn_CPed_SetPedPositionInCar;
static fn_CVehicle_GetBaseVehicleType_t fn_CVehicle_GetBaseVehicleType;
static fn_CVehicleModelInfo_GetHandlingId_t fn_CVehicleModelInfo_GetHandlingId;
static fn_CVehicleModelInfo_GetVehicleUpgrade_t fn_CVehicleModelInfo_GetVehicleUpgrade;
static fn_CVehicleModelInfo_SetVehicleUpgrade_t fn_CVehicleModelInfo_SetVehicleUpgrade;
static fn_CModelInfo_IsVehicleModelType_t fn_CModelInfo_IsVehicleModelType;
static fn_CVehicle_AddVehicleUpgrade_t fn_CVehicle_AddVehicleUpgrade;
static fn_CVehicle_GetVehicleUpgradeArray_t fn_CVehicle_GetVehicleUpgradeArray;
static fn_CAutomobile_NitrousControl_t fn_CAutomobile_NitrousControl;
static fn_CAutomobile_FixTyre_t fn_CAutomobile_FixTyre;
static fn_cHandlingDataMgr_GetPointer_t fn_HandlingGetPointer;
static void *g_mod_handling_manager = NULL;
static uint16_t *g_mi_nitro_small = NULL;
static uint16_t *g_mi_nitro_large = NULL;
static uint16_t *g_mi_nitro_double = NULL;
static uint16_t *g_mi_hydraulics = NULL;
static uint16_t *g_mi_stereo = NULL;
static fn_CPathFind_FindNodeClosestToCoors_t fn_FindNodeClosestToCoors;
static fn_CPathFind_FindNodePointer_t fn_FindNodePointer;
static void **g_vehicle_pool_ptr_addr = NULL;
static void *g_the_paths = NULL;
static CVector *g_police_restart_points = NULL;
static uint16_t *g_num_police_restarts = NULL;
static char *g_pickups_array = NULL;
static uint16_t *g_mi_money = NULL;
static uint16_t *g_mi_bodyarmour = NULL;
static uint16_t *g_mi_health = NULL;
static char *g_players_base = NULL;

static int g_ok = 0;
static int g_net_started = 0;
static uintptr_t g_base = 0;

// ---- configuration ----
static char g_host[128] = "127.0.0.1";
static char g_port[16] = "7777";
static char g_name[32] = "player";
static char g_user_dir[400] = "";
static char g_profile_path[512] = "";
static char g_save_path[512] = "";
static int g_peds_enabled = 1;

// ---- shared state (protected by g_lock) ----
struct LocalState {
    int ready;
    float x, y, z, h, hp, ar;
    int weapon, ammo;
    int gang;
    unsigned char clothes[SIZE_CLOTHES];
};
struct Peer {
    int present;
    int has_state;
    int id;
    char name[32];
    float x, y, z, h, hp, ar;
    int weapon, ammo;
    int gang;
    unsigned char clothes[SIZE_CLOTHES];
};
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static struct LocalState g_local;
static struct Peer g_peers[MAX_PEERS];
static char g_out_events[MAX_OUT_EVENTS][160];
static int g_out_head = 0, g_out_tail = 0;
struct PendingDrop { int used; float x, y, z; int money; int weapon; int ammo; };
static struct PendingDrop g_pending_drops[MAX_PENDING_DROPS];
static int g_pending_kill_self = 0;
static int g_my_id = 0;

// ---- main-thread remote ped bookkeeping ----
struct RemotePed {
    int used;
    int id;
    void *ped;
    float lx, ly, lz, lh;
    unsigned long last_state_tick;
    int dead;
    double respawn_at;
};
static struct RemotePed g_peds[MAX_PEERS];
static unsigned long g_tick_counter = 0;

// ---- crash log (MP/crash.log): signal + fault PC + register context + last mod events ----
#define CRASH_LOG_RING 80
static char g_crash_log_path[600] = "crash.log";
static char g_log_ring[CRASH_LOG_RING][220];
static volatile int g_log_ring_count = 0;
static volatile int g_log_ring_next = 0;

static void crash_remember(const char *msg)
{
    int n = g_log_ring_next;
    snprintf(g_log_ring[n], sizeof(g_log_ring[n]), "%s", msg);
    g_log_ring_next = (n + 1) % CRASH_LOG_RING;
    if (g_log_ring_count < CRASH_LOG_RING)
        g_log_ring_count++;
}

static void crash_write_str(int fd, const char *str)
{
    if (!str) return;
    size_t len = strlen(str);
    while (len > 0) {
        ssize_t w = write(fd, str, len);
        if (w <= 0) break;
        str += w;
        len -= (size_t)w;
    }
}

static void crash_handler(int sig, siginfo_t *info, void *uctx)
{
    int fd = open(g_crash_log_path, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0)
        fd = open("crash.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd >= 0) {
        char buf[1024];
        struct timespec rt;
        clock_gettime(CLOCK_REALTIME, &rt);
        unsigned long pc = 0, lr = 0, sp = 0;
#if defined(__aarch64__)
        if (uctx) {
            ucontext_t *uc = (ucontext_t *)uctx;
            pc = (unsigned long)uc->uc_mcontext.pc;
            lr = (unsigned long)uc->uc_mcontext.regs[30];
            sp = (unsigned long)uc->uc_mcontext.sp;
        }
#endif
        int n = snprintf(buf, sizeof(buf),
            "\n==== GTA SA MP crash %ld.%03ld ====\n"
            "signal=%d (%s) si_code=%d fault_addr=%p\n"
            "pc=0x%lx lr=0x%lx sp=0x%lx game_base=0x%lx (pc-game=0x%lx lr-game=0x%lx)\n"
            "mod_state: ready=%d player=(%.2f %.2f %.2f) tick=%lu\n",
            (long)rt.tv_sec, (long)(rt.tv_nsec / 1000000),
            sig, strsignal(sig), info ? info->si_code : 0, info ? info->si_addr : NULL,
            pc, lr, sp, (unsigned long)g_base,
            g_base ? (pc - (unsigned long)g_base) : 0UL,
            g_base ? (lr - (unsigned long)g_base) : 0UL,
            g_local.ready, g_local.x, g_local.y, g_local.z, g_tick_counter);
        crash_write_str(fd, buf);
        int count = g_log_ring_count;
        int next = g_log_ring_next;
        int start = (next - count + CRASH_LOG_RING) % CRASH_LOG_RING;
        crash_write_str(fd, "last mod events (oldest first):\n");
        for (int i = 0; i < count; i++) {
            int idx = (start + i) % CRASH_LOG_RING;
            crash_write_str(fd, "  [gtamp] ");
            crash_write_str(fd, g_log_ring[idx]);
            crash_write_str(fd, "\n");
        }
        void *bt[48];
        int nb = backtrace(bt, 48);
        crash_write_str(fd, "backtrace:\n");
        for (int i = 0; i < nb; i++) {
            Dl_info di;
            unsigned long a = (unsigned long)bt[i];
            if (dladdr(bt[i], &di) && di.dli_sname) {
                unsigned long so = a - (unsigned long)di.dli_saddr;
                const char *where = "?";
                if (di.dli_fname) {
                    const char *sl = strrchr(di.dli_fname, '/');
                    where = sl ? sl + 1 : di.dli_fname;
                }
                int m = snprintf(buf, sizeof(buf), "  #%d 0x%lx %s %s+0x%lx",
                                 i, a, where, di.dli_sname, so);
                crash_write_str(fd, buf);
                if (strstr(where, "gta_sa") && g_base) {
                    m = snprintf(buf, sizeof(buf), " (gta_sa+0x%lx)", a - (unsigned long)g_base);
                    crash_write_str(fd, buf);
                }
                crash_write_str(fd, "\n");
            } else {
                int m = snprintf(buf, sizeof(buf), "  #%d 0x%lx", i, a);
                crash_write_str(fd, buf);
                if (g_base && a >= (unsigned long)g_base && a < (unsigned long)g_base + 0x2000000UL) {
                    m = snprintf(buf, sizeof(buf), " gta_sa+0x%lx", a - (unsigned long)g_base);
                    crash_write_str(fd, buf);
                }
                crash_write_str(fd, "\n");
            }
        }
        fsync(fd);
        close(fd);
    }
    struct timespec rt;
    clock_gettime(CLOCK_REALTIME, &rt);
    char msg[160];
    int n = snprintf(msg, sizeof(msg), "\n[gtamp] CRASH signal %d written to %s\n", sig, g_crash_log_path);
    if (n > 0) { ssize_t wr = write(2, msg, (size_t)n); (void)wr; }
    // Restore default action and re-raise so the process exits with the expected signal.
    signal(sig, SIG_DFL);
    raise(sig);
    _exit(128 + sig);
}

static void install_crash_handlers(void)
{
    static unsigned char altstack[65536];
    static int installed = 0;
    stack_t ss;
    ss.ss_sp = altstack;
    ss.ss_size = sizeof(altstack);
    ss.ss_flags = 0;
    sigaltstack(&ss, NULL);
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = crash_handler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    static const int sigs[] = {SIGSEGV, SIGBUS, SIGABRT, SIGFPE, SIGILL};
    for (unsigned i = 0; i < sizeof(sigs) / sizeof(sigs[0]); i++) {
        struct sigaction old;
        // Install unless it is already our own handler (reinstall if the game replaced it).
        if (sigaction(sigs[i], NULL, &old) == 0 && old.sa_sigaction == crash_handler)
            continue;
        sigaction(sigs[i], &sa, NULL);
    }
    installed = 1;
    (void)installed;
}

static double now_seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static void log_msg(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    fprintf(stderr, "[gtamp] %s\n", buf);
    fflush(stderr);
    crash_remember(buf);
}

static uintptr_t find_base(void)
{
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f)
        return 0;
    char line[1024];
    uintptr_t base = 0;
    while (fgets(line, sizeof(line), f)) {
        if (!strstr(line, "/gta_sa"))
            continue;
        unsigned long start = 0, end = 0, off = 0;
        char perm[8] = "";
        if (sscanf(line, "%lx-%lx %7s %lx", &start, &end, perm, &off) != 4)
            continue;
        if (off == 0) {
            base = (uintptr_t)start;
            break;
        }
    }
    fclose(f);
    return base;
}

static void patch_code_ret(void *addr)
{
#if defined(__aarch64__)
    if (!addr)
        return;
    long ps = sysconf(_SC_PAGESIZE);
    if (ps <= 0)
        ps = 4096;
    uintptr_t page = (uintptr_t)addr & ~(uintptr_t)(ps - 1);
    if (mprotect((void *)page, (size_t)ps, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        log_msg("crash hotfix: mprotect failed for %p (%s)", addr, strerror(errno));
        return;
    }
    uint32_t ret_insn = 0xd65f03c0u;
    memcpy(addr, &ret_insn, sizeof(ret_insn));
    __builtin___clear_cache((char *)addr, (char *)addr + sizeof(ret_insn));
    mprotect((void *)page, (size_t)ps, PROT_READ | PROT_EXEC);
#else
    (void)addr;
#endif
}

static void disable_particle_free_up_hotfix(void)
{
    if (!g_base)
        return;
    void *fn = (void *)(g_base + SYM_FxManager_FreeUpParticle);
    patch_code_ret(fn);
    log_msg("crash hotfix: FxManager::FreeUpParticle disabled in memory (particle pool exhaustion guard)");
}

static void install_safety_hooks(void);
static bool hook_CarGetOut_ProcessPed(void *task, void *ped);
static bool hook_CarJumpOut_ProcessPed(void *task, void *ped);
static void clean_stale_moving_entities(void);

#define RESOLVE(fn, name, type) \
    fn = (type)(g_base + SYM_##name); \
    if (!fn) { log_msg("missing symbol " #name); g_ok = 0; return; }

static void resolve_symbols(void)
{
    g_ok = 1;
    g_base = find_base();
    if (!g_base) {
        log_msg("could not find gta_sa base address");
        g_ok = 0;
        return;
    }
    RESOLVE(fn_FindPlayerPed, FindPlayerPed, fn_FindPlayerPed_t);
    RESOLVE(fn_FindPlayerCoors, FindPlayerCoors, fn_FindPlayerCoors_t);
    RESOLVE(fn_FindPlayerHeading, FindPlayerHeading, fn_FindPlayerHeading_t);
    RESOLVE(fn_CPed_new, CPed_new, fn_CPed_new_t);
    RESOLVE(fn_CPed_ctor, CPed_ctor, fn_CPed_ctor_t);
    RESOLVE(fn_CPed_SetModelIndex, CPed_SetModelIndex, fn_CPed_SetModelIndex_t);
    RESOLVE(fn_CPed_Teleport, CPed_Teleport, fn_CPed_Teleport_t);
    RESOLVE(fn_CPed_dtor, CPed_dtor, fn_CPed_dtor_t);
    RESOLVE(fn_CPed_delete, CPed_delete, fn_CPed_delete_t);
    RESOLVE(fn_CPed_SetPedState, CPed_SetPedState, fn_CPed_SetPedState_t);
    RESOLVE(fn_CPed_SetCurrentWeapon, CPed_SetCurrentWeapon, fn_CPed_SetCurrentWeapon_t);
    RESOLVE(fn_CPed_SetCharCreatedBy, CPed_SetCharCreatedBy, fn_CPed_SetCharCreatedBy_t);
    RESOLVE(fn_CPed_GetPlayerData, CPed_GetPlayerData, fn_CPed_GetPlayerData_t);
    RESOLVE(fn_CPlaceable_SetHeading, CPlaceable_SetHeading, fn_CPlaceable_SetHeading_t);
    RESOLVE(fn_CWorld_Add, CWorld_Add, fn_CWorld_Add_t);
    RESOLVE(fn_CWorld_Remove, CWorld_Remove, fn_CWorld_Remove_t);
    RESOLVE(fn_CStreaming_RequestModel, CStreaming_RequestModel, fn_CStreaming_RequestModel_t);
    RESOLVE(fn_CStreaming_LoadAllRequestedModels, CStreaming_LoadAllRequestedModels, fn_CStreaming_LoadAllRequestedModels_t);
    RESOLVE(fn_CStreaming_HasModelLoaded, CStreaming_HasModelLoaded, fn_CStreaming_HasModelLoaded_t);
    RESOLVE(fn_PcSave_SaveSlot, PcSave_SaveSlot, fn_PcSave_SaveSlot_t);
    g_pcsave_helper = (void *)(g_base + SYM_PcSaveHelper);
    RESOLVE(fn_CPed_GiveWeapon, CPed_GiveWeapon, fn_CPed_GiveWeapon_t);
    RESOLVE(fn_CPickups_GenerateNewOne, CPickups_GenerateNewOne, fn_CPickups_GenerateNewOne_t);
    RESOLVE(fn_CPickups_GenerateNewOne_WeaponType, CPickups_GenerateNewOne_WeaponType, fn_CPickups_GenerateNewOne_WeaponType_t);
    RESOLVE(fn_CPlaceable_GetPosition, CPlaceable_GetPosition, fn_CPlaceable_GetPosition_t);
    RESOLVE(fn_CWorld_FindGroundZFor3DCoord, CWorld_FindGroundZFor3DCoord, fn_CWorld_FindGroundZFor3DCoord_t);
    RESOLVE(fn_FindClosestHospital, CRestart_FindClosestHospital, fn_CRestart_FindClosest_t);
    RESOLVE(fn_FindClosestPolice, CRestart_FindClosestPolice, fn_CRestart_FindClosest_t);
    RESOLVE(fn_AddTaskDefault, CPedIntelligence_AddTaskDefault, fn_CPedIntelligence_AddTaskDefault_t);
    RESOLVE(fn_ClearTasks, CPedIntelligence_ClearTasks, fn_CPedIntelligence_ClearTasks_t);
    RESOLVE(fn_CTask_new, CTask_new, fn_CTask_new_t);
    RESOLVE(fn_KillTask_ctor, CTaskComplexKillPedOnFoot_ctor, fn_CTaskComplexKillPedOnFoot_ctor_t);
    RESOLVE(fn_CPed_SetPedType, CPed_SetPedType, fn_CPed_SetPedType_t);
    RESOLVE(fn_CVehicle_new, CVehicle_new, fn_CVehicle_new_t);
    RESOLVE(fn_CHeli_ctor, CHeli_ctor, fn_CHeli_ctor_t);
    RESOLVE(fn_CCivilianPed_ctor, CCivilianPed_ctor, fn_CCivilianPed_ctor_t);
    RESOLVE(fn_CVehicle_SetVehicleCreatedBy, CVehicle_SetVehicleCreatedBy, fn_CVehicle_SetVehicleCreatedBy_t);
    disable_particle_free_up_hotfix();
    RESOLVE(fn_CPlaceable_SetOrientation, CPlaceable_SetOrientation, fn_CPlaceable_SetOrientation_t);
    RESOLVE(fn_CPlaceable_SetPosition, CPlaceable_SetPosition, fn_CPlaceable_SetPosition_t);
    RESOLVE(fn_CEntity_SetStatus, CEntity_SetStatus, fn_CEntity_SetStatus_t);
    RESOLVE(fn_CVehicle_SetCarDoorLocks, CVehicle_SetCarDoorLocks, fn_CVehicle_SetCarDoorLocks_t);
    RESOLVE(fn_CPlayerInfo_KillPlayer, CPlayerInfo_KillPlayer, fn_CPlayerInfo_KillPlayer_t);
    RESOLVE(fn_CPlayerInfo_ArrestPlayer, CPlayerInfo_ArrestPlayer, fn_CPlayerInfo_ArrestPlayer_t);
    RESOLVE(fn_CGameLogic_ForceDeathRestart, CGameLogic_ForceDeathRestart, fn_CGameLogic_ForceDeathRestart_t);
    RESOLVE(fn_TestSphereAgainstWorld, CWorld_TestSphereAgainstWorld, fn_CWorld_TestSphereAgainstWorld_t);
    RESOLVE(fn_CPlayerPed_SetWantedLevel, CPlayerPed_SetWantedLevel, fn_CPlayerPed_SetWantedLevel_t);
    RESOLVE(fn_CPed_FlagToDestroyWhenNextProcessed, CPed_FlagToDestroyWhenNextProcessed, fn_CPed_FlagToDestroyWhenNextProcessed_t);
    RESOLVE(fn_CHeli_dtor, CHeli_dtor, fn_CHeli_dtor_t);
    RESOLVE(fn_FindPlayerVehicle, FindPlayerVehicle, fn_FindPlayerVehicle_t);
    RESOLVE(fn_CModelInfo_GetModelInfo, CModelInfo_GetModelInfo, fn_CModelInfo_GetModelInfo_t);
    RESOLVE(fn_CVehicleModelInfo_SetVehicleFreq, CVehicleModelInfo_SetVehicleFreq, fn_CVehicleModelInfo_SetVehicleFreq_t);
    RESOLVE(fn_CPad_GetPad, CPad_GetPad, fn_CPad_GetPad_t);
    RESOLVE(fn_CPad_GetCarGunFired, CPad_GetCarGunFired, fn_CPad_GetCarGunFired_t);
    RESOLVE(fn_CVehicle_FirePlaneGuns, CVehicle_FirePlaneGuns, fn_CVehicle_FireGuns_t);
    RESOLVE(fn_CVehicle_FireFixedMachineGuns, CVehicle_FireFixedMachineGuns, fn_CVehicle_FireGuns_t);
    g_ped_pool_ptr_addr = (void **)(g_base + SYM_CPools_ms_pPedPool);
    RESOLVE(fn_SetInPassengerCtor, CTaskSimpleCarSetPedInAsPassenger_ctor, fn_CTaskSimpleCarSetPedInAsPassenger_ctor_t);
    RESOLVE(fn_SetInPassengerWarp, CTaskSimpleCarSetPedInAsPassenger_SetWarping, fn_CTaskSimpleCarSetPedInAsPassenger_SetWarping_t);
    RESOLVE(fn_SetInPassengerProcess, CTaskSimpleCarSetPedInAsPassenger_ProcessPed, fn_CTaskSimpleCarSetPedInAsPassenger_ProcessPed_t);
    RESOLVE(fn_SetInPassengerDelete, CTaskSimpleCarSetPedInAsPassenger_Delete, fn_CTaskSimpleCarSetPedInAsPassenger_Delete_t);
    RESOLVE(fn_CarGetOut_ComputeAnimID, CTaskSimpleCarGetOut_ComputeAnimID, fn_CTaskSimpleCarExit_ComputeAnimID_t);
    RESOLVE(fn_CarJumpOut_ComputeAnimID, CTaskSimpleCarJumpOut_ComputeAnimID, fn_CTaskSimpleCarExit_ComputeAnimID_t);
    RESOLVE(fn_SetPedOutCtor, CTaskSimpleCarSetPedOut_ctor, fn_CTaskSimpleCarSetPedOut_ctor_t);
    RESOLVE(fn_SetPedOutWarp, CTaskSimpleCarSetPedOut_SetWarping, fn_CTaskSimpleCarSetPedOut_SetWarping_t);
    RESOLVE(fn_SetPedOutProcess, CTaskSimpleCarSetPedOut_ProcessPed, fn_CTaskSimpleCarSetPedOut_ProcessPed_t);
    RESOLVE(fn_SetPedOutDtor, CTaskSimpleCarSetPedOut_dtor, fn_CTaskSimpleCarSetPedOut_dtor_t);
    RESOLVE(fn_ComputeTargetDoorToExit, CCarEnterExit_ComputeTargetDoorToExit, fn_CCarEnterExit_ComputeTargetDoorToExit_t);
    RESOLVE(fn_ListGetHeadPtr, CPtrListDoubleLink_GetHeadPtr, fn_CPtrListDoubleLink_GetHeadPtr_t);
    RESOLVE(fn_NodeGetPtr, CPtrNode_GetPtr, fn_CPtrNode_GetPtr_t);
    RESOLVE(fn_NodeGetNextPtr, CPtrNode_GetNextPtr, fn_CPtrNode_GetNextPtr_t);
    RESOLVE(fn_NodeRemove, CPtrNodeDoubleLink_Remove, fn_CPtrNodeDoubleLink_Remove_t);
    RESOLVE(fn_NodeDelete, CPtrNodeDoubleLink_delete, fn_CPtrNodeDoubleLink_delete_t);
    g_moving_list_addr = (void *)(g_base + SYM_CWorld_ms_listMovingEntityPtrs);
    g_anim_assoc_groups_addr = (void *)(g_base + SYM_CAnimManager_ms_aAnimAssocGroups);
    g_num_anim_assoc_defs = (int *)(g_base + SYM_CAnimManager_ms_numAnimAssocDefinitions);
    g_cplaceable_vptr = (uintptr_t)(g_base + SYM_CPlaceable_vtable + 16);
    g_orig_CarGetOut_ProcessPed = (fn_CTaskSimpleCarExit_ProcessPed_t)(g_base + SYM_CTaskSimpleCarGetOut_ProcessPed);
    g_orig_CarJumpOut_ProcessPed = (fn_CTaskSimpleCarExit_ProcessPed_t)(g_base + SYM_CTaskSimpleCarJumpOut_ProcessPed);
    g_car_groups = (uint16_t *)(g_base + SYM_CPopulation_m_CarGroups);
    g_num_car_groups = (int16_t *)(g_base + SYM_CPopulation_m_nNumCarsInGroup);
    g_appropriate_loaded_cars = (int16_t *)(g_base + SYM_CPopulation_m_AppropriateLoadedCars);
    RESOLVE(fn_CVehicle_delete, CVehicle_delete, fn_CVehicle_delete_t);
    RESOLVE(fn_CAutomobile_ctor, CAutomobile_ctor, fn_CAutomobile_ctor_t);
    RESOLVE(fn_CAutomobile_PlaceOnRoadProperly, CAutomobile_PlaceOnRoadProperly, fn_CAutomobile_PlaceOnRoadProperly_t);
    RESOLVE(fn_CAutomobile_SetModelIndex, CAutomobile_SetModelIndex, fn_CAutomobile_SetModelIndex_t);
    RESOLVE(fn_CPed_SetPedPositionInCar, CPed_SetPedPositionInCar, fn_CPed_SetPedPositionInCar_t);
    RESOLVE(fn_CVehicle_GetBaseVehicleType, CVehicle_GetBaseVehicleType, fn_CVehicle_GetBaseVehicleType_t);
    RESOLVE(fn_CVehicleModelInfo_GetHandlingId, CVehicleModelInfo_GetHandlingId, fn_CVehicleModelInfo_GetHandlingId_t);
    RESOLVE(fn_CVehicleModelInfo_GetVehicleUpgrade, CVehicleModelInfo_GetVehicleUpgrade, fn_CVehicleModelInfo_GetVehicleUpgrade_t);
    RESOLVE(fn_CVehicleModelInfo_SetVehicleUpgrade, CVehicleModelInfo_SetVehicleUpgrade, fn_CVehicleModelInfo_SetVehicleUpgrade_t);
    RESOLVE(fn_CModelInfo_IsVehicleModelType, CModelInfo_IsVehicleModelType, fn_CModelInfo_IsVehicleModelType_t);
    RESOLVE(fn_CVehicle_AddVehicleUpgrade, CVehicle_AddVehicleUpgrade, fn_CVehicle_AddVehicleUpgrade_t);
    RESOLVE(fn_CVehicle_GetVehicleUpgradeArray, CVehicle_GetVehicleUpgradeArray, fn_CVehicle_GetVehicleUpgradeArray_t);
    RESOLVE(fn_CAutomobile_NitrousControl, CAutomobile_NitrousControl, fn_CAutomobile_NitrousControl_t);
    RESOLVE(fn_CAutomobile_FixTyre, CAutomobile_FixTyre, fn_CAutomobile_FixTyre_t);
    RESOLVE(fn_HandlingGetPointer, cHandlingDataMgr_GetPointer, fn_cHandlingDataMgr_GetPointer_t);
    g_mod_handling_manager = (void *)(g_base + SYM_mod_HandlingManager);
    g_mi_nitro_small = (uint16_t *)(g_base + SYM_MI_NITRO_BOTTLE_SMALL);
    g_mi_nitro_large = (uint16_t *)(g_base + SYM_MI_NITRO_BOTTLE_LARGE);
    g_mi_nitro_double = (uint16_t *)(g_base + SYM_MI_NITRO_BOTTLE_DOUBLE);
    g_mi_hydraulics = (uint16_t *)(g_base + SYM_MI_HYDRAULICS);
    g_mi_stereo = (uint16_t *)(g_base + SYM_MI_STEREO_UPGRADE);
    g_vehicle_pool_ptr_addr = (void **)(g_base + SYM_CPools_ms_pVehiclePool);
    RESOLVE(fn_FindNodeClosestToCoors, CPathFind_FindNodeClosestToCoors, fn_CPathFind_FindNodeClosestToCoors_t);
    RESOLVE(fn_FindNodePointer, CPathFind_FindNodePointer, fn_CPathFind_FindNodePointer_t);
    g_the_paths = (void *)(g_base + SYM_ThePaths);
    g_police_restart_points = (CVector *)(g_base + SYM_CRestart_PoliceRestartPoints);
    g_num_police_restarts = (uint16_t *)(g_base + SYM_CRestart_NumberOfPoliceRestarts);
    g_pickups_array = (char *)(g_base + SYM_CPickups_aPickUps);
    g_mi_money = (uint16_t *)(g_base + SYM_MI_MONEY);
    g_mi_bodyarmour = (uint16_t *)(g_base + SYM_MI_PICKUP_BODYARMOUR);
    g_mi_health = (uint16_t *)(g_base + SYM_MI_PICKUP_HEALTH);
    g_players_base = (char *)(g_base + SYM_CWorld_Players);
    install_safety_hooks();
    log_msg("resolved game symbols, base=0x%lx", (unsigned long)g_base);
}

static void sanitize_name(const char *in, char *out, size_t outsz)
{
    size_t n = 0;
    if (in) {
        for (size_t i = 0; in[i] && n + 1 < outsz && i < 24; i++) {
            unsigned char c = (unsigned char)in[i];
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '_' || c == '-')
                out[n++] = (char)c;
        }
    }
    if (n == 0 && outsz > 1) {
        strncpy(out, "player", outsz - 1);
        out[outsz - 1] = 0;
        return;
    }
    out[n] = 0;
}

static void hex_encode(const unsigned char *in, int len, char *out)
{
    static const char hexd[] = "0123456789abcdef";
    for (int i = 0; i < len; i++) {
        out[i * 2] = hexd[(in[i] >> 4) & 0xf];
        out[i * 2 + 1] = hexd[in[i] & 0xf];
    }
    out[len * 2] = 0;
}

static int hex_val(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int hex_decode(const char *in, unsigned char *out, int len)
{
    if ((int)strlen(in) < len * 2)
        return 0;
    for (int i = 0; i < len; i++) {
        int hi = hex_val(in[i * 2]);
        int lo = hex_val(in[i * 2 + 1]);
        if (hi < 0 || lo < 0)
            return 0;
        out[i] = (unsigned char)((hi << 4) | lo);
    }
    return 1;
}

static int send_all(int fd, const char *data, size_t len)
{
    while (len > 0) {
        ssize_t n = send(fd, data, len, MSG_NOSIGNAL);
        if (n <= 0) {
            if (n < 0 && errno == EINTR)
                continue;
            return 0;
        }
        data += n;
        len -= (size_t)n;
    }
    return 1;
}

static struct Peer *find_or_create_peer(int id)
{
    for (int i = 0; i < MAX_PEERS; i++) {
        if (g_peers[i].present && g_peers[i].id == id)
            return &g_peers[i];
    }
    for (int i = 0; i < MAX_PEERS; i++) {
        if (!g_peers[i].present) {
            memset(&g_peers[i], 0, sizeof(g_peers[i]));
            g_peers[i].present = 1;
            g_peers[i].id = id;
            strcpy(g_peers[i].name, "player");
            return &g_peers[i];
        }
    }
    return NULL;
}

static void handle_server_line(char *line)
{
    char *save = NULL;
    char *cmd = strtok_r(line, " ", &save);
    if (!cmd)
        return;
    if (!strcmp(cmd, "I")) {
        char *id = strtok_r(NULL, " ", &save);
        if (id) {
            g_my_id = atoi(id);
            log_msg("connected to server (id %s)", id);
        }
    } else if (!strcmp(cmd, "P")) {
        char *id = strtok_r(NULL, " ", &save);
        char *name = strtok_r(NULL, " ", &save);
        if (!id || !name)
            return;
        int pid = atoi(id);
        pthread_mutex_lock(&g_lock);
        struct Peer *p = find_or_create_peer(pid);
        if (p)
            sanitize_name(name, p->name, sizeof(p->name));
        pthread_mutex_unlock(&g_lock);
    } else if (!strcmp(cmd, "S")) {
        char *t[12];
        int n = 0;
        for (int i = 0; i < 12; i++) {
            t[i] = strtok_r(NULL, " ", &save);
            if (!t[i])
                break;
            n++;
        }
        if (n < 10)
            return;
        int pid = atoi(t[0]);
        pthread_mutex_lock(&g_lock);
        struct Peer *p = find_or_create_peer(pid);
        if (p) {
            sanitize_name(t[1], p->name, sizeof(p->name));
            p->x = (float)atof(t[2]);
            p->y = (float)atof(t[3]);
            p->z = (float)atof(t[4]);
            p->h = (float)atof(t[5]);
            p->hp = (float)atof(t[6]);
            p->ar = (float)atof(t[7]);
            p->weapon = atoi(t[8]);
            p->ammo = atoi(t[9]);
            if (n >= 11)
                hex_decode(t[10], p->clothes, SIZE_CLOTHES);
            if (n >= 12)
                p->gang = atoi(t[11]);
            p->has_state = 1;
        }
        pthread_mutex_unlock(&g_lock);
    } else if (!strcmp(cmd, "L")) {
        char *id = strtok_r(NULL, " ", &save);
        if (!id)
            return;
        int pid = atoi(id);
        pthread_mutex_lock(&g_lock);
        for (int i = 0; i < MAX_PEERS; i++) {
            if (g_peers[i].present && g_peers[i].id == pid) {
                g_peers[i].present = 0;
                g_peers[i].has_state = 0;
            }
        }
        pthread_mutex_unlock(&g_lock);
        log_msg("player %d left", pid);
    } else if (!strcmp(cmd, "C")) {
        char *id = strtok_r(NULL, " ", &save);
        char *text = strtok_r(NULL, "", &save);
        if (id && text)
            log_msg("chat <%s>: %s", id, text);
    } else if (!strcmp(cmd, "E")) {
        char *sid = strtok_r(NULL, " ", &save);
        char *evt = strtok_r(NULL, " ", &save);
        if (!sid || !evt)
            return;
        int sender = atoi(sid);
        if (!strcmp(evt, "kill")) {
            char *victim = strtok_r(NULL, " ", &save);
            if (victim && atoi(victim) == g_my_id && g_my_id != 0) {
                pthread_mutex_lock(&g_lock);
                g_pending_kill_self = 1;
                pthread_mutex_unlock(&g_lock);
                log_msg("killed by player %d (server event)", sender);
            }
        } else if (!strcmp(evt, "drop")) {
            char *tx = strtok_r(NULL, " ", &save);
            char *ty = strtok_r(NULL, " ", &save);
            char *tz = strtok_r(NULL, " ", &save);
            char *ta = strtok_r(NULL, " ", &save);
            if (tx && ty && tz && ta) {
                pthread_mutex_lock(&g_lock);
                for (int i = 0; i < MAX_PENDING_DROPS; i++) {
                    if (!g_pending_drops[i].used) {
                        g_pending_drops[i].used = 1;
                        g_pending_drops[i].x = (float)atof(tx);
                        g_pending_drops[i].y = (float)atof(ty);
                        g_pending_drops[i].z = (float)atof(tz);
                        g_pending_drops[i].money = atoi(ta);
                        g_pending_drops[i].weapon = 0;
                        g_pending_drops[i].ammo = 0;
                        break;
                    }
                }
                pthread_mutex_unlock(&g_lock);
            }
        } else if (!strcmp(evt, "weapon")) {
            char *tx = strtok_r(NULL, " ", &save);
            char *ty = strtok_r(NULL, " ", &save);
            char *tz = strtok_r(NULL, " ", &save);
            char *tw = strtok_r(NULL, " ", &save);
            char *ta = strtok_r(NULL, " ", &save);
            if (tx && ty && tz && tw && ta) {
                pthread_mutex_lock(&g_lock);
                for (int i = 0; i < MAX_PENDING_DROPS; i++) {
                    if (!g_pending_drops[i].used) {
                        g_pending_drops[i].used = 1;
                        g_pending_drops[i].x = (float)atof(tx);
                        g_pending_drops[i].y = (float)atof(ty);
                        g_pending_drops[i].z = (float)atof(tz);
                        g_pending_drops[i].money = 0;
                        g_pending_drops[i].weapon = atoi(tw);
                        g_pending_drops[i].ammo = atoi(ta);
                        break;
                    }
                }
                pthread_mutex_unlock(&g_lock);
            }
        } else if (!strcmp(evt, "territory")) {
            char *rest = strtok_r(NULL, "", &save);
            (void)rest;
        }
    } else if (!strcmp(cmd, "T")) {
        char *rest = strtok_r(NULL, "", &save);
        if (rest)
            log_msg("territory: %s", rest);
    }
}

static void clear_all_peers(void)
{
    pthread_mutex_lock(&g_lock);
    int count = 0;
    for (int i = 0; i < MAX_PEERS; i++) {
        if (g_peers[i].present)
            count++;
        g_peers[i].present = 0;
        g_peers[i].has_state = 0;
    }
    pthread_mutex_unlock(&g_lock);
    (void)count;
}

static int connect_one(struct addrinfo *ai, int timeout_ms)
{
    int fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
    if (fd < 0)
        return -1;
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    int r = connect(fd, ai->ai_addr, ai->ai_addrlen);
    if (r < 0 && errno != EINPROGRESS) {
        close(fd);
        return -1;
    }
    if (r < 0) {
        struct pollfd pfd;
        pfd.fd = fd;
        pfd.events = POLLOUT;
        int pr = poll(&pfd, 1, timeout_ms);
        if (pr <= 0) {
            close(fd);
            return -1;
        }
        int err = 0;
        socklen_t elen = sizeof(err);
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &elen) < 0 || err != 0) {
            close(fd);
            return -1;
        }
    }
    fcntl(fd, F_SETFL, flags);
    return fd;
}

static int connect_server(void)
{
    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;  // IPv4, IPv6 and hostnames (DNS A/AAAA)
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo *res = NULL;
    int gai = getaddrinfo(g_host, g_port, &hints, &res);
    if (gai != 0 || !res) {
        log_msg("could not resolve %s:%s (%s)", g_host, g_port, gai_strerror(gai));
        return -1;
    }
    int fd = -1;
    int tried = 0;
    for (struct addrinfo *ai = res; ai; ai = ai->ai_next) {
        tried++;
        fd = connect_one(ai, 3500);
        if (fd >= 0) {
            char hoststr[INET6_ADDRSTRLEN] = "?";
            void *src = NULL;
            if (ai->ai_family == AF_INET)
                src = &((struct sockaddr_in *)ai->ai_addr)->sin_addr;
            else if (ai->ai_family == AF_INET6)
                src = &((struct sockaddr_in6 *)ai->ai_addr)->sin6_addr;
            if (src)
                inet_ntop(ai->ai_family, src, hoststr, sizeof(hoststr));
            log_msg("connected to %s:%s via %s (%s)", g_host, g_port, hoststr,
                    ai->ai_family == AF_INET6 ? "IPv6" : "IPv4");
            int one = 1;
            setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
            break;
        }
    }
    freeaddrinfo(res);
    if (fd < 0 && tried > 0)
        log_msg("connect to %s:%s failed on all %d resolved address(es)", g_host, g_port, tried);
    return fd;
}

static void send_hello(int fd)
{
    char clothes[SIZE_CLOTHES * 2 + 1];
    char name[32];
    pthread_mutex_lock(&g_lock);
    hex_encode(g_local.clothes, SIZE_CLOTHES, clothes);
    sanitize_name(g_name, name, sizeof(name));
    pthread_mutex_unlock(&g_lock);
    char line[512];
    int n = snprintf(line, sizeof(line), "H %s %s %d %d %d %d\n",
                     name, clothes, WEAPON_PISTOL, 100, 50, 100);
    if (n > 0)
        send_all(fd, line, (size_t)n);
}

static void send_state(int fd)
{
    char clothes[SIZE_CLOTHES * 2 + 1];
    struct LocalState st;
    pthread_mutex_lock(&g_lock);
    st = g_local;
    pthread_mutex_unlock(&g_lock);
    if (!st.ready)
        return;
    hex_encode(st.clothes, SIZE_CLOTHES, clothes);
    char line[512];
    int n = snprintf(line, sizeof(line), "S %.3f %.3f %.3f %.3f %.1f %.1f %d %d %s %d\n",
                     st.x, st.y, st.z, st.h, st.hp, st.ar, st.weapon, st.ammo, clothes, st.gang);
    if (n > 0)
        send_all(fd, line, (size_t)n);
}

static void enqueue_event(const char *fmt, ...)
{
    char buf[150];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    pthread_mutex_lock(&g_lock);
    int next = (g_out_tail + 1) % MAX_OUT_EVENTS;
    if (next != g_out_head) {
        strncpy(g_out_events[g_out_tail], buf, sizeof(g_out_events[0]) - 1);
        g_out_events[g_out_tail][sizeof(g_out_events[0]) - 1] = 0;
        g_out_tail = next;
    }
    pthread_mutex_unlock(&g_lock);
}

static void flush_events(int fd)
{
    while (1) {
        char buf[160];
        int have = 0;
        pthread_mutex_lock(&g_lock);
        if (g_out_head != g_out_tail) {
            strcpy(buf, g_out_events[g_out_head]);
            g_out_head = (g_out_head + 1) % MAX_OUT_EVENTS;
            have = 1;
        }
        pthread_mutex_unlock(&g_lock);
        if (!have)
            break;
        char line[180];
        int n = snprintf(line, sizeof(line), "E %s\n", buf);
        if (n > 0 && !send_all(fd, line, (size_t)n))
            break;
    }
}

static void *net_thread(void *arg)
{
    (void)arg;
    int fd = -1;
    int logged_fail = 0;
    while (1) {
        if (fd < 0) {
            fd = connect_server();
            if (fd < 0) {
                if (!logged_fail) {
                    log_msg("waiting for server %s:%s", g_host, g_port);
                    logged_fail = 1;
                }
                usleep(1000 * 1000);
                continue;
            }
            logged_fail = 0;
            send_hello(fd);
        }
        char inbuf[16384];
        size_t used = 0;
        int connected = 1;
        double last_send = 0.0;
        while (connected) {
            struct pollfd pfd;
            pfd.fd = fd;
            pfd.events = POLLIN;
            int r = poll(&pfd, 1, 50);
            if (r < 0 && errno != EINTR) {
                connected = 0;
                break;
            }
            if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
                connected = 0;
                break;
            }
            if (pfd.revents & POLLIN) {
                if (used >= sizeof(inbuf) - 1)
                    used = 0;
                ssize_t n = recv(fd, inbuf + used, sizeof(inbuf) - 1 - used, 0);
                if (n <= 0) {
                    if (n < 0 && errno == EINTR)
                        continue;
                    connected = 0;
                    break;
                }
                used += (size_t)n;
                inbuf[used] = 0;
                char *start = inbuf;
                char *nl;
                while ((nl = strchr(start, '\n')) != NULL) {
                    *nl = 0;
                    if (nl > start) {
                        char *cr = strchr(start, '\r');
                        if (cr)
                            *cr = 0;
                        if (*start)
                            handle_server_line(start);
                    }
                    start = nl + 1;
                }
                if (start != inbuf) {
                    size_t remain = (size_t)(inbuf + used - start);
                    memmove(inbuf, start, remain);
                    used = remain;
                    inbuf[used] = 0;
                }
            }
            flush_events(fd);
            double now = now_seconds();
            if (now - last_send >= 0.10) {
                send_state(fd);
                last_send = now;
            }
        }
        close(fd);
        fd = -1;
        clear_all_peers();
        log_msg("disconnected from server, retrying...");
        usleep(1000 * 1000);
    }
    return NULL;
}

static void set_ped_heading(void *ped, float h)
{
    if (ped) {
        fn_CPlaceable_SetHeading(ped, h);
        *(float *)((char *)ped + OFF_CPED_HEADING) = h;
    }
}

static void *spawn_remote_ped(const struct Peer *peer)
{
    if (!fn_CPed_new || !fn_CCivilianPed_ctor)
        return NULL;
    if (fn_CStreaming_HasModelLoaded && !fn_CStreaming_HasModelLoaded(0)) {
        if (fn_CStreaming_RequestModel)
            fn_CStreaming_RequestModel(0, 0);
        if (fn_CStreaming_LoadAllRequestedModels)
            fn_CStreaming_LoadAllRequestedModels(false);
    }
    void *ped = fn_CPed_new(SIZE_CPED);
    if (!ped)
        return NULL;
    fn_CCivilianPed_ctor(ped, PEDTYPE_CIVMALE, 0);
    if (fn_CPed_SetCharCreatedBy)
        fn_CPed_SetCharCreatedBy(ped, CHAR_MISSION);
    fn_CWorld_Add(ped);
    fn_CPed_Teleport(ped, (CVector){peer->x, peer->y, peer->z}, 1);
    set_ped_heading(ped, peer->h);
    *(float *)((char *)ped + OFF_CPED_HEALTH) = 150.0f;
    if (fn_CPed_GiveWeapon) {
        int wpn = peer->weapon > 0 && peer->weapon < 60 ? peer->weapon : WEAPON_PISTOL;
        fn_CPed_GiveWeapon(ped, wpn, 150, false);
        if (fn_CPed_SetCurrentWeapon)
            fn_CPed_SetCurrentWeapon(ped, wpn);
    }
    fn_CPed_SetPedState(ped, PED_IDLE);
    return ped;
}

static void destroy_remote_ped(void *ped)
{
    if (!ped)
        return;
    if (fn_CPed_FlagToDestroyWhenNextProcessed) {
        fn_CPed_FlagToDestroyWhenNextProcessed(ped);
        return;
    }
    if (fn_CWorld_Remove)
        fn_CWorld_Remove(ped);
    if (fn_CPed_dtor)
        fn_CPed_dtor(ped);
    if (fn_CPed_delete)
        fn_CPed_delete(ped);
}

static void update_remote_peds(const struct Peer snap[MAX_PEERS], double now)
{
    unsigned long tick = ++g_tick_counter;
    for (int i = 0; i < MAX_PEERS; i++) {
        if (!snap[i].present || !snap[i].has_state)
            continue;
        struct RemotePed *rp = NULL;
        for (int j = 0; j < MAX_PEERS; j++) {
            if (g_peds[j].used && g_peds[j].id == snap[i].id) {
                rp = &g_peds[j];
                break;
            }
        }
        if (!rp) {
            if (!g_peds_enabled)
                continue;
            for (int j = 0; j < MAX_PEERS; j++) {
                if (!g_peds[j].used) {
                    rp = &g_peds[j];
                    break;
                }
            }
            if (!rp)
                continue;
            memset(rp, 0, sizeof(*rp));
            rp->used = 1;
            rp->id = snap[i].id;
            rp->lx = rp->ly = rp->lz = rp->lh = 1e30f;
        }
        if (!rp->ped) {
            if (rp->dead && now < rp->respawn_at)
                continue;
            rp->ped = spawn_remote_ped(&snap[i]);
            rp->dead = 0;
            rp->lx = rp->ly = rp->lz = rp->lh = 1e30f;
            if (!rp->ped)
                continue;
            log_msg("spawned remote player ped %s (id %d) at %.1f %.1f %.1f", snap[i].name, snap[i].id, snap[i].x, snap[i].y, snap[i].z);
        }
        if (*(float *)((char *)rp->ped + OFF_CPED_HEALTH) <= 0.0f) {
            if (!rp->dead) {
                rp->dead = 1;
                rp->respawn_at = now + 5.0;
                log_msg("remote player %s (id %d) killed; loot drop via server event, respawn in 5s", snap[i].name, snap[i].id);
                enqueue_event("kill %d 0", snap[i].id);
                destroy_remote_ped(rp->ped);
                rp->ped = NULL;
            }
            continue;
        }
        float dx = snap[i].x - rp->lx;
        float dy = snap[i].y - rp->ly;
        float dz = snap[i].z - rp->lz;
        float dh = snap[i].h - rp->lh;
        if (dx * dx + dy * dy + dz * dz > 0.0004f || dh * dh > 0.0004f) {
            fn_CPed_Teleport(rp->ped, (CVector){snap[i].x, snap[i].y, snap[i].z}, 0);
            set_ped_heading(rp->ped, snap[i].h);
            rp->lx = snap[i].x;
            rp->ly = snap[i].y;
            rp->lz = snap[i].z;
            rp->lh = snap[i].h;
        }
        if (tick - rp->last_state_tick > 30) {
            fn_CPed_SetPedState(rp->ped, PED_IDLE);
            rp->last_state_tick = tick;
        }
    }
    // remove peds whose peer is gone
    for (int j = 0; j < MAX_PEERS; j++) {
        if (!g_peds[j].used)
            continue;
        int still = 0;
        for (int i = 0; i < MAX_PEERS; i++) {
            if (snap[i].present && snap[i].has_state && snap[i].id == g_peds[j].id) {
                still = 1;
                break;
            }
        }
        if (!still) {
            destroy_remote_ped(g_peds[j].ped);
            memset(&g_peds[j], 0, sizeof(g_peds[j]));
        }
    }
}

static void destroy_all_remote_peds(void)
{
    for (int j = 0; j < MAX_PEERS; j++) {
        if (g_peds[j].used) {
            destroy_remote_ped(g_peds[j].ped);
            memset(&g_peds[j], 0, sizeof(g_peds[j]));
        }
    }
}

static CVector get_ped_pos(void *ped, float fx, float fy, float fz)
{
    if (fn_CPlaceable_GetPosition && ped) {
        CVector *v = fn_CPlaceable_GetPosition(ped);
        if (v)
            return *v;
    }
    CVector f = {fx, fy, fz};
    return f;
}

static void write_profile_json(const struct LocalState *st)
{
    if (!g_profile_path[0])
        return;
    char clothes[SIZE_CLOTHES * 2 + 1];
    hex_encode(st->clothes, SIZE_CLOTHES, clothes);
    char tmp[520];
    snprintf(tmp, sizeof(tmp), "%s.tmp", g_profile_path);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return;
    fprintf(f, "; GTA SA MP profile (generated by libgtamp)\n");
    fprintf(f, "name=%s\n", g_name);
    fprintf(f, "clothes=%s\n", clothes);
    fprintf(f, "weapon=%d\n", st->weapon);
    fprintf(f, "ammo=%d\n", st->ammo);
    fprintf(f, "health=%.1f\n", st->hp);
    fprintf(f, "armour=%.1f\n", st->ar);
    fprintf(f, "x=%.3f\n", st->x);
    fprintf(f, "y=%.3f\n", st->y);
    fprintf(f, "z=%.3f\n", st->z);
    if (g_save_path[0])
        fprintf(f, "mp_profile_save=%s\n", g_save_path);
    fclose(f);
    rename(tmp, g_profile_path);
}

static int g_have_profile_save = 0;
static int g_defaults_applied = 0;
static int g_defaults_reapplied = 0;
static double g_defaults_at = 0.0;
static int g_save_attempts = 0;
static double g_in_game_since = 0.0;
static double g_last_save_try = 0.0;
static double g_last_profile_write = 0.0;
static unsigned char g_last_clothes[SIZE_CLOTHES];

static void apply_default_loadout(void *ped)
{
    *(float *)((char *)ped + OFF_CPED_MAXHEALTH) = 100.0f;
    *(float *)((char *)ped + OFF_CPED_HEALTH) = 100.0f;
    *(float *)((char *)ped + OFF_CPED_ARMOUR) = 50.0f;
    if (fn_CPed_GiveWeapon)
        fn_CPed_GiveWeapon(ped, WEAPON_PISTOL, 100, false);
    if (fn_CPed_SetCurrentWeapon)
        fn_CPed_SetCurrentWeapon(ped, WEAPON_PISTOL);
    {
        int slot = (int)*(signed char *)((char *)ped + OFF_CPED_CURRENTWEAPON);
        char *ws = (char *)ped + OFF_CPED_WEAPONSLOTS + (slot < 0 ? 0 : slot) * SIZE_CWEAPON;
        log_msg("defaults readback: slot=%d weapon=%d ammo=%d", slot, *(int *)(ws + OFF_CWEAPON_TYPE), *(int *)(ws + OFF_CWEAPON_AMMOTOTAL));
    }
    log_msg("applied default MP loadout (clothes default, pistol 100, armour 50)");
}


static double g_last_cmd_check = 0.0;

static void write_drop_result(const char *line)
{
    if (!g_user_dir[0])
        return;
    char path[520], tmp[540];
    snprintf(path, sizeof(path), "%s/gtamp_drop.result", g_user_dir);
    snprintf(tmp, sizeof(tmp), "%s/gtamp_drop.result.tmp", g_user_dir);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return;
    fprintf(f, "%s\n", line);
    fclose(f);
    rename(tmp, path);
}

static void do_drop_money(long amount, int near_player, const struct LocalState *st, const char *token)
{
    char result[320];
    if (!st->ready) {
        snprintf(result, sizeof(result), "error not_in_game %s", token);
        write_drop_result(result);
        log_msg("drop money request ignored: player not in game");
        return;
    }
    if (!fn_CPickups_GenerateNewOne || !g_pickups_array || !g_mi_money) {
        snprintf(result, sizeof(result), "error pickup_symbols_unavailable %s", token);
        write_drop_result(result);
        log_msg("drop money failed: pickup symbols unavailable");
        return;
    }
    int found = 0;
    float mx = 0.0f, my = 0.0f, mz = 0.0f;
    int marker_price = 0;
    double best = 1e30;
    if (!near_player) {
        for (int i = 0; i < NUMPICKUPS; i++) {
            char *p = g_pickups_array + (size_t)i * SIZE_CPICKUP;
            unsigned char type = 0;
            int16_t cx = 0, cy = 0, cz = 0;
            int32_t price = 0;
            memcpy(&type, p + OFF_CPICKUP_TYPE, 1);
            if (type != PICKUP_TYPE_PROPERTY_FORSALE)
                continue;
            memcpy(&cx, p + OFF_CPICKUP_COORSX, 2);
            memcpy(&cy, p + OFF_CPICKUP_COORSY, 2);
            memcpy(&cz, p + OFF_CPICKUP_COORSZ, 2);
            memcpy(&price, p + OFF_CPICKUP_MONETARY, 4);
            float fx = (float)cx / 8.0f;
            float fy = (float)cy / 8.0f;
            float fz = (float)cz / 8.0f;
            double dx = (double)fx - (double)st->x;
            double dy = (double)fy - (double)st->y;
            double dz = (double)fz - (double)st->z;
            double d2 = dx * dx + dy * dy + dz * dz;
            if (d2 < best) {
                best = d2;
                mx = fx; my = fy; mz = fz;
                marker_price = price;
                found = 1;
            }
        }
    }
    CVector drop;
    const char *where;
    if (found) {
        drop.x = mx + 1.5f;
        drop.y = my + 1.5f;
        drop.z = mz;
        where = "property";
        log_msg("found for-sale property marker (price %d) at %.2f %.2f %.2f", marker_price, mx, my, mz);
    } else {
        drop.x = st->x + 1.2f;
        drop.y = st->y + 1.2f;
        drop.z = st->z;
        where = "player";
        if (!near_player)
            log_msg("no for-sale property marker active, dropping near player instead");
    }
    uint32_t money_model = (uint32_t)(*g_mi_money);
    int idx = fn_CPickups_GenerateNewOne(drop, money_model, PICKUP_TYPE_MONEY_PERSIST,
                                         (unsigned int)amount, 0, false, NULL);
    if (idx < 0) {
        snprintf(result, sizeof(result), "error no_free_pickup_slot %s", token);
        write_drop_result(result);
        log_msg("drop money failed: no free pickup slot");
        return;
    }
    log_msg("dropped $%ld cash pickup near %s at %.2f %.2f %.2f (pickup index %d)", amount, where, drop.x, drop.y, drop.z, idx);
    snprintf(result, sizeof(result), "ok %ld %s %.2f %.2f %.2f %d %s", amount, where, drop.x, drop.y, drop.z, idx, token);
    write_drop_result(result);
}

static void poll_drop_command(const struct LocalState *st, double now)
{
    if (now - g_last_cmd_check < 0.2)
        return;
    g_last_cmd_check = now;
    if (!g_user_dir[0])
        return;
    char path[512];
    snprintf(path, sizeof(path), "%s/gtamp_drop.cmd", g_user_dir);
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char buf[512];
    buf[0] = 0;
    if (!fgets(buf, sizeof(buf), f)) {
        fclose(f);
        unlink(path);
        return;
    }
    fclose(f);
    unlink(path);
    char cmd[16] = "", mode[16] = "", token[64] = "";
    long amount = 0;
    int n = sscanf(buf, "%15s %ld %15s %63s", cmd, &amount, mode, token);
    if (n < 4 || strcmp(cmd, "drop") != 0 || amount <= 0 || amount > 100000000 || !token[0]) {
        char result[256];
        snprintf(result, sizeof(result), "error bad_command %s", token[0] ? token : "-");
        write_drop_result(result);
        log_msg("drop money: bad command file");
        return;
    }
    do_drop_money(amount, strcmp(mode, "player") == 0, st, token);
}


// ============================================================================
// Gangs, PvP drops, respawn/busted, world loot and territory helpers
// ============================================================================

struct Npc {
    int used;
    int team;  // 0 = green Grove ally, 1 = purple Ballas enemy
    void *ped;
    void *target;
    int weapon;
    float lx, ly, lz;
    int drops_done;
    double dead_at;
    double next_task_check;
    int mode;      // allies: 0 = follower/recruited, 1 = stationed at church (recruitable)
    int recruited; // ally counts for your gang while recruited
    float post_x, post_y, post_z;
};
static int ped_in_vehicle(void *ped);
static int ped_pool_ptr_valid(void *target);
static struct Npc g_allies[MAX_GANG];
static struct Npc g_enemies[MAX_ENEMIES];
static uint32_t g_rng_state = 0x9e3779b9u;

struct LoadoutSnapshot {
    int weapon[13];
    int ammo[13];
    int count;
    int valid;
};
static struct LoadoutSnapshot g_last_loadout;
static struct LoadoutSnapshot g_respawn_loadout;
static int g_prev_player_state = 0;
static int g_respawn_action = 0;  // 1 = died (keep weapons), 2 = busted (dropped at police station)
static CVector g_last_player_pos = {0, 0, 0};
static double g_next_loot = 0.0, g_next_cash = 0.0, g_next_bridge = 0.0, g_next_enemy_wave = 0.0;
static double g_last_heli_check = 0.0;
static int g_pending_allies = 0;
static int g_pending_enemies = 0;
static int g_pending_heli = 0;
struct ChurchJob { int active; int remaining; float x, y, z; };
static struct ChurchJob g_church_jobs[16];
static int g_churches_loaded = 0;
struct Church { float x, y, z; };
static struct Church g_churches[16];
static int g_num_churches = 0;
static int g_church_spawned[16];
static int g_auto_ally_spawned = 0;
static double g_last_wanted_clear = 0.0;
static int g_in_church_safe = 0;
static double g_next_tank = 0.0;
static int g_pending_tank = 0;
static int g_auto_session_started = 0;
static double g_next_open_heli = 0.0;
struct CustomCarUpgrade {
    void *veh;
    int armor;
    int tyres;
    int reinforced;
};
static struct CustomCarUpgrade g_custom_cars[16];
static double g_last_custom_car_check = 0.0;
static int g_all_vehicle_mods_patched = 0;
static double g_outdoor_since = 0.0;
static double g_next_ped_spawn_time = 0.0;
static double g_last_ready_time = 0.0;
static double g_next_family_wave = 0.0;
static int g_player_in_vehicle = 0;
static double g_last_banshee_update = 0.0;
static int g_banshee_groups_patched = 0;
static int g_banshee_freq_set = 0;
static int g_banshee_in_loaded = 0;
struct TankSpot { float x, y, z; };
static struct TankSpot g_garages[16];
static int g_num_garages = 0;
static int g_garages_loaded = 0;

static uint32_t xrand(void)
{
    uint32_t x = g_rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng_state = x;
    return x;
}
static int rnd_int(int lo, int hi)
{
    if (hi <= lo) return lo;
    return lo + (int)(xrand() % (uint32_t)(hi - lo + 1));
}
static float rnd_float(void)
{
    return (float)(xrand() & 0xffffff) / 16777216.0f;
}

static float ground_z_at(float x, float y, float zref, bool *found)
{
    bool ok = false;
    float z = zref;
    if (found) *found = false;
    if (fn_CWorld_FindGroundZFor3DCoord) {
        z = fn_CWorld_FindGroundZFor3DCoord(x, y, zref, &ok, NULL);
        if (ok) {
            if (found) *found = true;
            return z;
        }
    }
    return zref;
}

static CVector random_ground_pos(CVector center, float minr, float maxr)
{
    for (int tries = 0; tries < 8; tries++) {
        float ang = rnd_float() * 6.2831853f;
        float dist = minr + rnd_float() * (maxr - minr);
        float x = center.x + cosf(ang) * dist;
        float y = center.y + sinf(ang) * dist;
        bool found = false;
        float z = ground_z_at(x, y, center.z + 2.0f, &found);
        if (found && fabsf(z - center.z) < 25.0f) {
            CVector v = {x, y, z};
            return v;
        }
    }
    CVector fallback = {center.x + minr, center.y + minr, center.z};
    return fallback;
}

static int heli_space_clear(CVector pos);

static int is_near_road(CVector pos, float cutoff)
{
    if (!fn_FindNodeClosestToCoors || !g_the_paths)
        return 0;
    CNodeAddrPOD node = fn_FindNodeClosestToCoors(g_the_paths, pos, 0 /*PFGRAPH_CARS*/, cutoff,
                                                  false, false, false, false, false);
    return node.Region != 0xffff;
}

static int is_sidewalk_spot(CVector pos)
{
    if (!fn_FindNodeClosestToCoors || !fn_FindNodePointer || !g_the_paths)
        return 0;
    CNodeAddrPOD node = fn_FindNodeClosestToCoors(g_the_paths, pos, 0 /*PFGRAPH_CARS*/, 25.0f,
                                                  false, false, false, false, false);
    if (node.Region == 0xffff)
        return 0;
    char *np = (char *)fn_FindNodePointer(g_the_paths, node);
    if (!np)
        return 0;
    int16_t cx = *(int16_t *)(np + 16);
    int16_t cy = *(int16_t *)(np + 18);
    float nx = (float)cx / 8.0f;
    float ny = (float)cy / 8.0f;
    float dx = pos.x - nx, dy = pos.y - ny;
    float dist = sqrtf(dx * dx + dy * dy);
    unsigned char width = *(unsigned char *)(np + 30);
    float half = (float)width / 16.0f;
    if (half < 2.0f) half = 2.0f;
    if (half > 8.0f) half = 8.0f;
    // just outside the carriageway half-width, on the pavement (sidewalk) band
    return (dist >= half + 0.6f && dist <= half + 5.0f);
}

static int is_clear_of_obstacles(CVector pos, float radius, float zoff)
{
    if (!fn_TestSphereAgainstWorld)
        return 1;
    CVector c = {pos.x, pos.y, pos.z + zoff};
    void *hit = fn_TestSphereAgainstWorld(c, radius, NULL, true, false, false, true, false, false);
    return hit == NULL;
}

static int is_outdoor_open(CVector pos, float radius)
{
    if (pos.z > 800.0f)  // GTA interior/property world heights start around 900-1100
        return 0;
    if (pos.z < -20.0f)
        return 0;
    return is_clear_of_obstacles(pos, radius, 1.0f);
}

static int random_open_ground_pos(CVector center, float minr, float maxr, float clearance,
                                  float zref_extra, float max_zdiff, int require_sidewalk, CVector *out)
{
    if (center.z > 800.0f)
        return 0;
    for (int tries = 0; tries < 36; tries++) {
        float ang = rnd_float() * 6.2831853f;
        float dist = minr + rnd_float() * (maxr - minr);
        float x = center.x + cosf(ang) * dist;
        float y = center.y + sinf(ang) * dist;
        bool found = false;
        float z = ground_z_at(x, y, center.z + zref_extra, &found);
        if (!found || fabsf(z - center.z) > max_zdiff)
            continue;
        CVector c = {x, y, z};
        if (!is_outdoor_open(c, clearance))
            continue;
        if (require_sidewalk && !is_sidewalk_spot(c))
            continue;
        *out = c;
        return 1;
    }
    return 0;
}

static int find_safe_follow_pos(CVector player, int idx, CVector *out)
{
    if (player.z > 800.0f)
        return 0;
    for (int k = 0; k < 12; k++) {
        float ang = 0.7f * (float)idx + (float)k * 0.5235988f;
        float dist = 2.0f + (float)(k % 3) * 1.5f;
        float x = player.x + cosf(ang) * dist;
        float y = player.y + sinf(ang) * dist;
        bool found = false;
        float z = ground_z_at(x, y, player.z + 2.0f, &found);
        if (!found || z > player.z + 1.5f || player.z - z > 4.0f)
            continue;
        CVector c = {x, y, z};
        if (!is_outdoor_open(c, 0.9f))
            continue;
        if (!is_sidewalk_spot(c))
            continue;
        *out = c;
        return 1;
    }
    return 0;
}

static int is_open_heli_spot(CVector pos, int check_road)
{
    if (pos.z > 800.0f)
        return 0;
    if (check_road && is_near_road(pos, 9.0f))
        return 0;
    if (!heli_space_clear(pos))
        return 0;
    if (!is_clear_of_obstacles(pos, 6.0f, 6.5f))  // bottom stays 0.5 m above ground
        return 0;
    // require a reasonably flat open patch around the skid/rotor footprint
    static const float offs[4][2] = {{5.0f, 0.0f}, {-5.0f, 0.0f}, {0.0f, 5.0f}, {0.0f, -5.0f}};
    for (int i = 0; i < 4; i++) {
        bool found = false;
        float gz = ground_z_at(pos.x + offs[i][0], pos.y + offs[i][1], pos.z + 6.0f, &found);
        if (!found || fabsf(gz - pos.z) > 4.0f)
            return 0;
    }
    return 1;
}

static int is_tank_spot_valid(CVector pos, int check_road)
{
    if (pos.z > 800.0f)
        return 0;
    if (check_road && is_near_road(pos, 2.5f))
        return 0;
    if (!is_clear_of_obstacles(pos, 2.0f, 2.6f))  // bottom of sphere stays 0.6 m above ground
        return 0;
    static const float offs[4][2] = {{2.6f, 0.0f}, {-2.6f, 0.0f}, {0.0f, 2.6f}, {0.0f, -2.6f}};
    for (int i = 0; i < 4; i++) {
        bool found = false;
        float gz = ground_z_at(pos.x + offs[i][0], pos.y + offs[i][1], pos.z + 3.0f, &found);
        if (!found || fabsf(gz - pos.z) > 2.8f)
            return 0;
    }
    return 1;
}

static void load_police_garages(void)
{
    if (g_garages_loaded)
        return;
    g_garages_loaded = 1;
    const char *path = getenv("GTAMP_POLICE_GARAGES");
    char fallback[520];
    if (!path || !*path) {
        snprintf(fallback, sizeof(fallback), "%s/police_garages.txt", g_user_dir);
        path = fallback;
    }
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\n' || *p == '\0')
            continue;
        float x, y, z;
        if (sscanf(p, "%f %f %f", &x, &y, &z) < 3)
            continue;
        if (g_num_garages >= 16)
            break;
        g_garages[g_num_garages].x = x;
        g_garages[g_num_garages].y = y;
        g_garages[g_num_garages].z = z;
        g_num_garages++;
    }
    fclose(f);
    if (g_num_garages > 0)
        log_msg("loaded %d explicit police garage tank spot(s) from %s", g_num_garages, path);
}

static int find_police_tank_spot(CVector player_pos, CVector *out)
{
    load_police_garages();
    if (g_num_garages > 0) {
        int best = 0;
        float bestd = 1e30f;
        for (int i = 0; i < g_num_garages; i++) {
            float dx = g_garages[i].x - player_pos.x, dy = g_garages[i].y - player_pos.y;
            float d = dx * dx + dy * dy;
            if (d < bestd) { bestd = d; best = i; }
        }
        for (int r = 0; r <= 3; r++) {
            for (int a = 0; a < 8; a++) {
                float ang = (float)a * 0.785398f;
                float x = g_garages[best].x + (r ? cosf(ang) * (float)r * 1.5f : 0.0f);
                float y = g_garages[best].y + (r ? sinf(ang) * (float)r * 1.5f : 0.0f);
                bool found = false;
                float z = ground_z_at(x, y, g_garages[best].z + 3.0f, &found);
                if (!found) z = g_garages[best].z;
                CVector c = {x, y, z};
                if (is_tank_spot_valid(c, 1)) {
                    *out = c;
                    return 1;
                }
            }
        }
    }
    if (!g_police_restart_points || !g_num_police_restarts)
        return 0;
    int count = *g_num_police_restarts;
    if (count > 10) count = 10;
    if (count <= 0)
        return 0;
    int best = 0;
    float bestd = 1e30f;
    for (int i = 0; i < count; i++) {
        float dx = g_police_restart_points[i].x - player_pos.x;
        float dy = g_police_restart_points[i].y - player_pos.y;
        float d = dx * dx + dy * dy;
        if (d < bestd) { bestd = d; best = i; }
    }
    CVector pt = g_police_restart_points[best];
    for (int pass = 0; pass < 2; pass++) {
        int radius_steps = pass == 0 ? 14 : 8;
        for (int r = 0; r <= radius_steps; r++) {
            int steps = r == 0 ? 1 : 16;
            for (int a = 0; a < steps; a++) {
                float ang = ((float)a / (float)steps) * 6.2831853f + (float)r * 0.37f;
                float dist = (float)r * 1.6f;
                float x = pt.x + cosf(ang) * dist;
                float y = pt.y + sinf(ang) * dist;
                bool found = false;
                float z = ground_z_at(x, y, pt.z + 6.0f, &found);
                if (!found)
                    continue;
                CVector c = {x, y, z};
                if (is_tank_spot_valid(c, pass == 0)) {
                    *out = c;
                    log_msg("police garage/yard spot found near police station %.1f %.1f %.1f -> %.1f %.1f %.1f%s", pt.x, pt.y, pt.z, x, y, z, pass == 0 ? "" : " (tight yard fallback)");
                    return 1;
                }
            }
        }
    }
    // very relaxed fallback right around the police station restart point (still outside, clear of walls)
    for (int r = 0; r <= 8; r++) {
        int steps = r == 0 ? 1 : 12;
        for (int a = 0; a < steps; a++) {
            float ang = ((float)a / (float)steps) * 6.2831853f + (float)r * 0.5f;
            float x = pt.x + cosf(ang) * (float)r * 2.0f;
            float y = pt.y + sinf(ang) * (float)r * 2.0f;
            bool found = false;
            float z = ground_z_at(x, y, pt.z + 8.0f, &found);
            if (!found)
                continue;
            CVector c = {x, y, z};
            if (c.z > 800.0f || !is_clear_of_obstacles(c, 2.0f, 2.6f))
                continue;
            *out = c;
            log_msg("police yard fallback spot near station %.1f %.1f %.1f -> %.1f %.1f %.1f", pt.x, pt.y, pt.z, x, y, z);
            return 1;
        }
    }
    *out = pt;
    log_msg("police garage spawn: using nearest police station restart point directly at %.1f %.1f %.1f (station area not streamed for clearance check)", pt.x, pt.y, pt.z);
    return 1;
}

static int spawn_money_pickup(CVector pos, int amount)
{
    if (!fn_CPickups_GenerateNewOne || !g_pickups_array || !g_mi_money || amount <= 0)
        return -1;
    return fn_CPickups_GenerateNewOne(pos, (unsigned int)(*g_mi_money), PICKUP_TYPE_MONEY_PERSIST,
                                      (unsigned int)amount, 0, false, NULL);
}

static int spawn_weapon_pickup(CVector pos, int weaponType, int ammo, int pickupType)
{
    if (!fn_CPickups_GenerateNewOne_WeaponType || weaponType <= 0 || weaponType >= 60)
        return -1;
    if (ammo < 0) ammo = 0;
    if (ammo > 10000) ammo = 10000;
    return fn_CPickups_GenerateNewOne_WeaponType(pos, weaponType, (unsigned char)pickupType,
                                                 (unsigned int)ammo, false, NULL);
}

static int spawn_armour_pickup(CVector pos, int pickupType)
{
    if (!fn_CPickups_GenerateNewOne || !g_mi_bodyarmour)
        return -1;
    unsigned int model = (unsigned int)(*g_mi_bodyarmour);
    if (model == 0 || model == 0xffff)
        return -1;
    return fn_CPickups_GenerateNewOne(pos, model, (unsigned char)pickupType, 0, 0, false, NULL);
}

static int read_player_state(void)
{
    if (!g_players_base)
        return 0;
    return (int)*(uint8_t *)(g_players_base + OFF_PLAYER_STATE);
}

static int read_player_score(void)
{
    if (!g_players_base)
        return 0;
    return *(int32_t *)(g_players_base + OFF_PLAYER_SCORE);
}

static void write_player_score(int score)
{
    if (!g_players_base || score < 0)
        score = 0;
    if (score > 999999999)
        score = 999999999;
    *(int32_t *)(g_players_base + OFF_PLAYER_SCORE) = score;
    *(int32_t *)(g_players_base + OFF_PLAYER_DISPLAYSCORE) = score;
}

static void capture_loadout(void *ped, struct LoadoutSnapshot *out)
{
    memset(out, 0, sizeof(*out));
    if (!ped)
        return;
    for (int i = 0; i < 13; i++) {
        char *slot = (char *)ped + OFF_CPED_WEAPONSLOTS + i * SIZE_CWEAPON;
        int wt = *(int *)(slot + OFF_CWEAPON_TYPE);
        int ammo = *(int *)(slot + OFF_CWEAPON_AMMOTOTAL);
        out->weapon[i] = wt;
        out->ammo[i] = ammo;
        if (wt > 0 && wt < 60)
            out->count++;
    }
    out->valid = 1;
}

static void restore_loadout(void *ped, const struct LoadoutSnapshot *lo)
{
    if (!ped || !lo || !lo->valid || !fn_CPed_GiveWeapon)
        return;
    int last_weapon = 0;
    int restored = 0;
    for (int i = 0; i < 13; i++) {
        int wt = lo->weapon[i];
        if (wt <= 0 || wt >= 60)
            continue;
        int ammo = lo->ammo[i] > 0 ? lo->ammo[i] : 1;
        fn_CPed_GiveWeapon(ped, wt, (unsigned int)ammo, false);
        last_weapon = wt;
        restored++;
    }
    if (last_weapon && fn_CPed_SetCurrentWeapon)
        fn_CPed_SetCurrentWeapon(ped, last_weapon);
    log_msg("respawn: restored %d weapon type(s) (weapons kept)", restored);
}

static int request_model_async(int model)
{
    if (!fn_CStreaming_HasModelLoaded || !fn_CStreaming_RequestModel)
        return 0;
    if (fn_CStreaming_HasModelLoaded(model))
        return 1;
    // STRFLAG_DONTDELETE (2) | STRFLAG_FORCE_LOAD (8) | STRFLAG_PRIORITY_LOAD (16)
    fn_CStreaming_RequestModel(model, 26);
    return fn_CStreaming_HasModelLoaded(model) ? 1 : 0;
}

static void clear_npc_target_ref(void *ped)
{
    for (int i = 0; i < MAX_GANG; i++)
        if (g_allies[i].used && g_allies[i].target == ped)
            g_allies[i].target = NULL;
    for (int i = 0; i < MAX_ENEMIES; i++)
        if (g_enemies[i].used && g_enemies[i].target == ped)
            g_enemies[i].target = NULL;
}

static void destroy_npc_ped(void *ped)
{
    if (!ped)
        return;
    clear_npc_target_ref(ped);
    if (g_ped_pool_ptr_addr && !ped_pool_ptr_valid(ped)) {
        log_msg("skip destroy: ped no longer in ped pool");
        return;
    }
    // Defer deletion to the game's own CWorld::Process cleanup (CPopulation::RemovePed).
    // Deleting a ped directly from the swap hook can leave dangling entries in the
    // CReferences lists that CEntity::PruneReferences walks during the next world update.
    if (fn_CPed_FlagToDestroyWhenNextProcessed) {
        fn_CPed_FlagToDestroyWhenNextProcessed(ped);
        return;
    }
    if (fn_CWorld_Remove)
        fn_CWorld_Remove(ped);
    if (fn_CPed_dtor)
        fn_CPed_dtor(ped);
    if (fn_CPed_delete)
        fn_CPed_delete(ped);
}

static float npc_health(void *ped)
{
    if (!ped)
        return 0.0f;
    return *(float *)((char *)ped + OFF_CPED_HEALTH);
}

static int alive_count(struct Npc *arr, int maxn)
{
    int c = 0;
    for (int i = 0; i < maxn; i++) {
        if (arr[i].used && arr[i].ped && !arr[i].drops_done && npc_health(arr[i].ped) > 0.0f)
            c++;
    }
    return c;
}

static int count_used(struct Npc *arr, int maxn)
{
    int c = 0;
    for (int i = 0; i < maxn; i++)
        if (arr[i].used)
            c++;
    return c;
}

static int family_reserved(void)
{
    int c = count_used(g_allies, MAX_GANG) + g_pending_allies;
    for (int i = 0; i < 16; i++)
        if (g_church_jobs[i].active)
            c += g_church_jobs[i].remaining;
    return c;
}

static int enemy_reserved(void)
{
    return count_used(g_enemies, MAX_ENEMIES) + g_pending_enemies;
}

static void assign_kill_task(void *ped, void *target)
{
    if (!ped || !target || !fn_AddTaskDefault || !fn_CTask_new || !fn_KillTask_ctor)
        return;
    void *intel = *(void **)((char *)ped + OFF_CPED_INTEL);
    if (!intel)
        return;
    void *task = fn_CTask_new(0x80);
    if (!task)
        return;
    fn_KillTask_ctor(task, target, -1, 0, 0, 0, 1);
    fn_AddTaskDefault(intel, task, true);
}

static void *spawn_npc(int team, CVector pos, int model, int pedType, int weapon)
{
    if (!fn_CPed_new || !fn_CCivilianPed_ctor)
        return NULL;
    if (!request_model_async(model))
        return NULL;
    void *ped = fn_CPed_new(SIZE_CPED);
    if (!ped)
        return NULL;
    fn_CCivilianPed_ctor(ped, (unsigned int)pedType, (unsigned int)model);
    if (fn_CPed_SetCharCreatedBy)
        fn_CPed_SetCharCreatedBy(ped, CHAR_MISSION);
    fn_CWorld_Add(ped);
    fn_CPed_Teleport(ped, pos, 1);
    fn_CPlaceable_SetHeading(ped, 0.0f);
    *(float *)((char *)ped + OFF_CPED_HEALTH) = team == 0 ? 200.0f : 100.0f;
    *(float *)((char *)ped + OFF_CPED_ARMOUR) = team == 0 ? 50.0f : 0.0f;
    if (weapon > 0 && fn_CPed_GiveWeapon) {
        fn_CPed_GiveWeapon(ped, weapon, 200, false);
        if (fn_CPed_SetCurrentWeapon)
            fn_CPed_SetCurrentWeapon(ped, weapon);
    }
    fn_CPed_SetPedState(ped, PED_IDLE);
    return ped;
}

static int find_free_npc(struct Npc *arr, int maxn)
{
    for (int i = 0; i < maxn; i++)
        if (!arr[i].used)
            return i;
    return -1;
}

static int spawn_ally_at(CVector center, int mode, int recruited)
{
    int idx = find_free_npc(g_allies, MAX_GANG);
    if (idx < 0)
        return 0;
    static const int models[3] = {MODEL_FAM1, MODEL_FAM2, MODEL_FAM3};
    int model = models[rnd_int(0, 2)];
    if (!request_model_async(model))
        return -1;
    CVector pos;
    if (mode) {
        // around churches: outside the building footprint, street-level ground found from above
        if (!random_open_ground_pos(center, 10.0f, 22.0f, 0.9f, 4.0f, 15.0f, 1, &pos))
            return -1;
    } else {
        // near player: same street level as the player, not inside walls/properties
        if (!random_open_ground_pos(center, 4.5f, 12.0f, 0.9f, 2.0f, 3.5f, 1, &pos))
            return -1;
    }
    void *ped = spawn_npc(0, pos, model, PEDTYPE_GANG2, WEAPON_PISTOL);
    if (!ped)
        return 0;
    memset(&g_allies[idx], 0, sizeof(g_allies[idx]));
    g_allies[idx].used = 1;
    g_allies[idx].team = 0;
    g_allies[idx].ped = ped;
    g_allies[idx].weapon = WEAPON_PISTOL;
    g_allies[idx].lx = pos.x; g_allies[idx].ly = pos.y; g_allies[idx].lz = pos.z;
    g_allies[idx].mode = mode;
    g_allies[idx].recruited = recruited ? 1 : 0;
    g_allies[idx].post_x = pos.x;
    g_allies[idx].post_y = pos.y;
    g_allies[idx].post_z = pos.z;
    if (recruited)
        log_msg("recruited green Grove member at %.1f %.1f %.1f (%d/%d alive)", pos.x, pos.y, pos.z, alive_count(g_allies, MAX_GANG), MAX_ACTIVE_FAMILY);
    else
        log_msg("spawned recruitable green Grove member near church at %.1f %.1f %.1f", pos.x, pos.y, pos.z);
    return 1;
}

static int spawn_ally_near(CVector center)
{
    return spawn_ally_at(center, 0, 1);
}

static int spawn_enemy_near(CVector center)
{
    int idx = find_free_npc(g_enemies, MAX_ENEMIES);
    if (idx < 0)
        return 0;
    static const int models[3] = {MODEL_BALLAS1, MODEL_BALLAS2, MODEL_BALLAS3};
    static const int weapons[3] = {WEAPON_PISTOL, WEAPON_MICRO_UZI, WEAPON_PISTOL};
    int wpn = weapons[rnd_int(0, 2)];
    int model = models[rnd_int(0, 2)];
    if (!request_model_async(model))
        return -1;
    CVector pos;
    if (!random_open_ground_pos(center, 4.5f, 12.0f, 0.9f, 2.0f, 4.0f, 1, &pos))
        return -1;
    void *ped = spawn_npc(1, pos, model, PEDTYPE_GANG1, wpn);
    if (!ped)
        return 0;
    memset(&g_enemies[idx], 0, sizeof(g_enemies[idx]));
    g_enemies[idx].used = 1;
    g_enemies[idx].team = 1;
    g_enemies[idx].ped = ped;
    g_enemies[idx].weapon = wpn;
    g_enemies[idx].lx = pos.x; g_enemies[idx].ly = pos.y; g_enemies[idx].lz = pos.z;
    log_msg("spawned purple Ballas enemy at %.1f %.1f %.1f", pos.x, pos.y, pos.z);
    return 1;
}

static void drop_loot_for_npc(struct Npc *npc, double now)
{
    if (!npc || !npc->ped || npc->drops_done)
        return;
    npc->drops_done = 1;
    npc->dead_at = now;
    CVector pos = get_ped_pos(npc->ped, npc->lx, npc->ly, npc->lz);
    npc->lx = pos.x; npc->ly = pos.y; npc->lz = pos.z;
    int money = npc->team == 1 ? rnd_int(200, 600) : rnd_int(50, 150);
    int ammo = rnd_int(40, 120);
    CVector mp = {pos.x + 0.3f, pos.y + 0.3f, pos.z};
    CVector wp = {pos.x - 0.4f, pos.y + 0.2f, pos.z};
    spawn_money_pickup(mp, money);
    spawn_weapon_pickup(wp, npc->weapon, ammo, PICKUP_TYPE_ONCE);
    enqueue_event("drop %.2f %.2f %.2f %d", mp.x, mp.y, mp.z, money);
    enqueue_event("weapon %.2f %.2f %.2f %d %d", wp.x, wp.y, wp.z, npc->weapon, ammo);
    log_msg("%s gang member died; dropped $%d and weapon %d", npc->team == 1 ? "purple Ballas" : "green Grove", money, npc->weapon);
}

static void *nearest_alive_enemy(CVector from)
{
    void *best = NULL;
    float bestd = 1e30f;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!g_enemies[i].used || !g_enemies[i].ped || g_enemies[i].drops_done || npc_health(g_enemies[i].ped) <= 0.0f)
            continue;
        CVector p = get_ped_pos(g_enemies[i].ped, 0.0f, 0.0f, 0.0f);
        float dx = p.x - from.x, dy = p.y - from.y, dz = p.z - from.z;
        float d = dx * dx + dy * dy + dz * dz;
        if (d < bestd) { bestd = d; best = g_enemies[i].ped; }
    }
    return best;
}

static void *nearest_alive_ally(CVector from)
{
    void *best = NULL;
    float bestd = 1e30f;
    for (int i = 0; i < MAX_GANG; i++) {
        if (!g_allies[i].used || !g_allies[i].ped || g_allies[i].drops_done || npc_health(g_allies[i].ped) <= 0.0f)
            continue;
        CVector p = get_ped_pos(g_allies[i].ped, 0.0f, 0.0f, 0.0f);
        float dx = p.x - from.x, dy = p.y - from.y, dz = p.z - from.z;
        float d = dx * dx + dy * dy + dz * dz;
        if (d < bestd) { bestd = d; best = g_allies[i].ped; }
    }
    return best;
}

static void update_gang_array(struct Npc *arr, int maxn, void *local_ped, const struct LocalState *st,
                              double now, unsigned long tick)
{
    for (int i = 0; i < maxn; i++) {
        struct Npc *n = &arr[i];
        if (!n->used || !n->ped)
            continue;
        if (!ped_pool_ptr_valid(n->ped)) {
            log_msg("gang member %d/%d vanished from ped pool; clearing stale reference", n->team, i);
            memset(n, 0, sizeof(*n));
            continue;
        }
        int16_t model = *(int16_t *)((char *)n->ped + OFF_CENTITY_MODEL);
        if ((n->team == 0 && !(model >= 105 && model <= 107)) ||
            (n->team == 1 && !(model >= 102 && model <= 104))) {
            log_msg("gang member %d/%d slot reused by model %d; clearing stale reference", n->team, i, model);
            memset(n, 0, sizeof(*n));
            continue;
        }
        if (ped_in_vehicle(n->ped)) {
            // Riders are positioned by their CTaskSimpleCarDrive (which calls
            // SetPedPositionInCar, including the bike pillion); no need to touch them here.
            n->target = NULL;
            continue;
        }
        if (npc_health(n->ped) <= 0.0f) {
            if (!n->drops_done)
                drop_loot_for_npc(n, now);
            if (now - n->dead_at >= 2.5) {
                destroy_npc_ped(n->ped);
                memset(n, 0, sizeof(*n));
            }
            continue;
        }
        CVector p = get_ped_pos(n->ped, n->lx, n->ly, n->lz);
        n->lx = p.x; n->ly = p.y; n->lz = p.z;
        if (n->team == 0) {
            if (n->mode == 1 && !n->recruited && local_ped) {
                CVector lp0 = get_ped_pos(local_ped, st->x, st->y, st->z);
                float ddx = lp0.x - p.x, ddy = lp0.y - p.y, ddz = lp0.z - p.z;
                if (ddx * ddx + ddy * ddy + ddz * ddz < 8.0f * 8.0f) {
                    n->recruited = 1;
                    n->mode = 0;
                    log_msg("player recruited stationed Grove member near church");
                }
            }
            void *enemy = nearest_alive_enemy(p);
            int attack_enemy = 0;
            if (enemy) {
                CVector ep = get_ped_pos(enemy, 0, 0, 0);
                float ex = ep.x - p.x, ey = ep.y - p.y;
                float range = (n->mode == 1 && !n->recruited) ? 75.0f : 1e6f;
                attack_enemy = (ex * ex + ey * ey < range * range);
            }
            if (enemy && attack_enemy) {
                if (n->target != enemy) {
                    n->target = enemy;
                    assign_kill_task(n->ped, enemy);
                }
            } else {
                n->target = NULL;
                if (n->mode == 1 && !n->recruited) {
                    float px = p.x - n->post_x, py = p.y - n->post_y, pz = p.z - n->post_z;
                    if (px * px + py * py + pz * pz > 16.0f)
                        fn_CPed_Teleport(n->ped, (CVector){n->post_x, n->post_y, n->post_z}, 0);
                } else {
                    float dx = p.x - st->x, dy = p.y - st->y, dz = p.z - st->z;
                    if (!g_player_in_vehicle && st->z < 800.0f && dx * dx + dy * dy + dz * dz > 64.0f) {
                        CVector dest;
                        CVector playerPos = {st->x, st->y, st->z};
                        if (find_safe_follow_pos(playerPos, i, &dest))
                            fn_CPed_Teleport(n->ped, dest, 0);
                    }
                }
            }
        } else {
            void *target = nearest_alive_ally(p);
            if (!target && local_ped && st->z < 800.0f && npc_health(local_ped) > 0.0f)
                target = local_ped;
            if (target && n->target != target) {
                n->target = target;
                assign_kill_task(n->ped, target);
            }
            if (local_ped) {
                CVector lp = get_ped_pos(local_ped, st->x, st->y, st->z);
                float dx = p.x - lp.x, dy = p.y - lp.y;
                if (!g_player_in_vehicle && st->z < 800.0f && dx * dx + dy * dy > 90.0f * 90.0f) {
                    CVector dest;
                    if (find_safe_follow_pos(lp, i, &dest))
                        fn_CPed_Teleport(n->ped, dest, 0);
                }
            }
        }
    }
}

static void destroy_all_npcs(void)
{
    for (int i = 0; i < MAX_GANG; i++) {
        if (g_allies[i].used && g_allies[i].ped)
            destroy_npc_ped(g_allies[i].ped);
        memset(&g_allies[i], 0, sizeof(g_allies[i]));
    }
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (g_enemies[i].used && g_enemies[i].ped)
            destroy_npc_ped(g_enemies[i].ped);
        memset(&g_enemies[i], 0, sizeof(g_enemies[i]));
    }
    for (int i = 0; i < 16; i++)
        memset(&g_church_jobs[i], 0, sizeof(g_church_jobs[i]));
}

static void broadcast_weapon_drop(CVector pos, int weapon, int ammo)
{
    if (weapon > 0 && weapon < 60)
        enqueue_event("weapon %.2f %.2f %.2f %d %d", pos.x, pos.y, pos.z, weapon, ammo);
}

static void handle_player_death(const struct LocalState *st)
{
    CVector pos = g_last_player_pos;
    if (pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f) {
        pos.x = st->x; pos.y = st->y; pos.z = st->z;
    }
    int score = read_player_score();
    int drop = 0;
    if (score > 0) {
        drop = score / 10;
        if (drop < 100) drop = score;
        if (drop > 2000) drop = 2000;
        if (drop > score) drop = score;
    }
    if (drop > 0) {
        write_player_score(score - drop);
        CVector mp = {pos.x + 0.3f, pos.y + 0.3f, pos.z};
        spawn_money_pickup(mp, drop);
        enqueue_event("drop %.2f %.2f %.2f %d", mp.x, mp.y, mp.z, drop);
        log_msg("player died: dropped $%d at %.2f %.2f %.2f", drop, mp.x, mp.y, mp.z);
    }
    g_respawn_loadout = g_last_loadout;
    g_respawn_action = 1;
    for (int i = 0; i < 13; i++) {
        int wt = g_last_loadout.weapon[i];
        int ammo = g_last_loadout.ammo[i];
        if (wt <= 0 || wt >= 60)
            continue;
        float ang = (float)i * 0.7f;
        CVector wp = {pos.x + cosf(ang) * 1.2f, pos.y + sinf(ang) * 1.2f, pos.z};
        spawn_weapon_pickup(wp, wt, ammo > 0 ? ammo : 1, PICKUP_TYPE_ONCE);
        broadcast_weapon_drop(wp, wt, ammo > 0 ? ammo : 1);
    }
    log_msg("death drops placed; weapons will be kept on respawn");
}

static void handle_player_busted(const struct LocalState *st)
{
    CVector pos = g_last_player_pos;
    if (pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f) {
        pos.x = st->x; pos.y = st->y; pos.z = st->z;
    }
    int score = read_player_score();
    int loss = score / 20;
    if (loss < 25) loss = score < 25 ? score : 25;
    if (loss > 500) loss = 500;
    if (loss > score) loss = score;
    if (loss > 0) {
        write_player_score(score - loss);
        log_msg("player busted: lost $%d", loss);
    }
    CVector police = {pos.x, pos.y, pos.z};
    float heading = 0.0f;
    if (fn_FindClosestPolice)
        fn_FindClosestPolice(pos, &police, &heading);
    if (police.x == 0.0f && police.y == 0.0f)
        police = pos;
    g_respawn_loadout = g_last_loadout;
    g_respawn_action = 2;
    int dropped = 0;
    for (int i = 0; i < 13; i++) {
        int wt = g_last_loadout.weapon[i];
        int ammo = g_last_loadout.ammo[i];
        if (wt <= 0 || wt >= 60)
            continue;
        float ang = (float)i * 0.7f;
        CVector wp = {police.x + cosf(ang) * 2.5f, police.y + sinf(ang) * 2.5f, police.z};
        spawn_weapon_pickup(wp, wt, ammo > 0 ? ammo : 1, PICKUP_TYPE_ONCE);
        broadcast_weapon_drop(wp, wt, ammo > 0 ? ammo : 1);
        dropped++;
    }
    log_msg("busted: dropped %d weapon pickup(s) near police station at %.1f %.1f %.1f", dropped, police.x, police.y, police.z);
}

static void handle_player_respawn(void *ped)
{
    if (g_respawn_action == 1) {
        restore_loadout(ped, &g_respawn_loadout);
        log_msg("respawned from death: kept weapons");
    } else if (g_respawn_action == 2) {
        log_msg("respawned after arrest: weapons are near the police station, collect them");
    }
    g_respawn_action = 0;
}

static void process_pending_events(const struct LocalState *st)
{
    if (!g_players_base)
        return;
    int kill_self = 0;
    struct PendingDrop drops[MAX_PENDING_DROPS];
    memset(drops, 0, sizeof(drops));
    pthread_mutex_lock(&g_lock);
    kill_self = g_pending_kill_self;
    g_pending_kill_self = 0;
    memcpy(drops, g_pending_drops, sizeof(drops));
    memset(g_pending_drops, 0, sizeof(g_pending_drops));
    pthread_mutex_unlock(&g_lock);
    if (kill_self && st->ready && read_player_state() == 0 && fn_CGameLogic_ForceDeathRestart) {
        log_msg("killed by another player");
        fn_CGameLogic_ForceDeathRestart();
    }
    if (!st->ready)
        return;
    for (int i = 0; i < MAX_PENDING_DROPS; i++) {
        if (!drops[i].used)
            continue;
        CVector pos = {drops[i].x, drops[i].y, drops[i].z};
        if (drops[i].money > 0) {
            spawn_money_pickup(pos, drops[i].money);
            log_msg("shared loot: $%d cash pickup dropped at %.1f %.1f %.1f", drops[i].money, pos.x, pos.y, pos.z);
        }
        if (drops[i].weapon > 0) {
            spawn_weapon_pickup(pos, drops[i].weapon, drops[i].ammo > 0 ? drops[i].ammo : 1, PICKUP_TYPE_ONCE);
            log_msg("shared loot: weapon %d pickup dropped at %.1f %.1f %.1f", drops[i].weapon, pos.x, pos.y, pos.z);
        }
    }
}

static void auto_world_loot(const struct LocalState *st, double now, int pstate)
{
    if (pstate != 0)
        return;
    if (g_next_loot == 0.0) g_next_loot = now + 8.0;
    if (g_next_cash == 0.0) g_next_cash = now + 18.0;
    if (g_next_bridge == 0.0) g_next_bridge = now + 12.0;
    if (g_next_enemy_wave == 0.0) g_next_enemy_wave = now + 60.0;
    CVector center = {st->x, st->y, st->z};
    if (now >= g_next_loot) {
        CVector p = random_ground_pos(center, 12.0f, 35.0f);
        static const int wpns[] = {WEAPON_PISTOL, WPN_DESERT_EAGLE, WEAPON_SHOTGUN, WEAPON_MICRO_UZI,
                                   WEAPON_MP5, WEAPON_AK47, WEAPON_SHOTGUN, WEAPON_MICRO_UZI};
        int wpn = wpns[rnd_int(0, (int)(sizeof(wpns) / sizeof(wpns[0])) - 1)];
        int ammo = rnd_int(50, 180);
        spawn_weapon_pickup(p, wpn, ammo, PICKUP_TYPE_ONCE_TIMEOUT_SLOW);
        CVector ap = {p.x + 1.2f, p.y + 0.4f, p.z};
        spawn_armour_pickup(ap, PICKUP_TYPE_ONCE_TIMEOUT_SLOW);
        log_msg("dropped nearby ammo crate (weapon %d, %d rounds) and armour at %.1f %.1f", wpn, ammo, p.x, p.y);
        g_next_loot = now + 28.0 + (float)rnd_int(0, 20);
    }
    if (now >= g_next_cash) {
        CVector p = random_ground_pos(center, 8.0f, 26.0f);
        spawn_money_pickup(p, 1000);
        log_msg("dropped $1000 alley cash at %.1f %.1f %.1f", p.x, p.y, p.z);
        g_next_cash = now + 42.0 + (float)rnd_int(0, 25);
    }
    if (now >= g_next_bridge) {
        bool found = false;
        float lowz = ground_z_at(st->x, st->y, st->z - 4.0f, &found);
        if (found && lowz < st->z - 5.5f) {
            CVector p = {st->x + 1.0f, st->y - 1.0f, lowz};
            static const int wpns[] = {WEAPON_MICRO_UZI, WEAPON_MP5, WEAPON_SHOTGUN, WEAPON_AK47, WPN_DESERT_EAGLE};
            int wpn = wpns[rnd_int(0, 4)];
            spawn_weapon_pickup(p, wpn, 120, PICKUP_TYPE_ONCE_TIMEOUT_SLOW);
            CVector ap = {p.x - 1.2f, p.y + 0.6f, p.z};
            spawn_armour_pickup(ap, PICKUP_TYPE_ONCE_TIMEOUT_SLOW);
            log_msg("dropped under-bridge stash (weapon %d + armour) at %.1f %.1f %.1f", wpn, p.x, p.y, p.z);
            g_next_bridge = now + 45.0 + (float)rnd_int(0, 30);
        }
    }
    int allies_alive = alive_count(g_allies, MAX_GANG);
    if (st->z < 800.0f && allies_alive >= 1 && now >= g_next_enemy_wave) {
        g_next_enemy_wave = now + 60.0;
        int freeE = MAX_ACTIVE_ENEMIES - enemy_reserved();
        if (freeE > 0) {
            g_pending_enemies += freeE;
            log_msg("minute Ballas wave: queued %d purple enemy spawns (alive/pending cap %d)", freeE, MAX_ACTIVE_ENEMIES);
        }
    }
}

// ---- vehicle pool helpers / green attack helicopters / helipads / carparks / tanks ----
#define VEHICLE_POOL_SLOT_SIZE 3136
#define POOL_OFF_STORAGE 0
#define POOL_OFF_FLAGS 8
#define POOL_OFF_SIZE 16
#define OFF_CVEHICLE_PDRIVER 1432
#define OFF_CVEHICLE_PPASSENGERS 1440
#define POOL_FLAG_IS_FREE 0x80
#define MODEL_RHINO 432

struct HeliPad { float x, y, z; int model; double next_try; };
static struct HeliPad g_pads[24];
static int g_num_pads = 0;
static int g_pads_loaded = 0;

struct Carpark { float x, y, zref; double next_try; };
static struct Carpark g_carparks[32];
static int g_num_carparks = 0;
static int g_carparks_loaded = 0;

#define MAX_BIGSPACES 32
#define MAX_HELIS_PER_BIG_SPACE 4
#define MAX_NEARBY_HUNTERS 4
struct BigSpace { float x, y, zref; char name[40]; double next_try; double next_tank; };
static struct BigSpace g_bigspaces[MAX_BIGSPACES];
static int g_num_bigspaces = 0;
static int g_bigspaces_loaded = 0;
static double g_last_bigspace_check = 0.0;
static void *g_prev_driver_vehicle = NULL;
static double g_next_board_check = 0.0;

#define OFF_CVEHICLE_MAXPASSENGERS 1508
#define OFF_CPED_MYVEHICLE 1792
#define PED_POOL_SLOT_SIZE 2488

static int is_standard_heli_model(int model)
{
    switch (model) {
    case 417: // Leviathan
    case 447: // Sea Sparrow
    case 465: // RC Raider
    case 469: // Sparrow
    case 487: // Maverick
    case 488: // VCN Maverick
    case 497: // Police Maverick
    case 501: // RC Goblin
    case 548: // Cargobob
    case 563: // Raindance
        return 1;
    default:
        return 0;
    }
}

static void vehicle_pool_info(char **storage, unsigned char **flags, int *count)
{
    *storage = NULL;
    *flags = NULL;
    *count = 0;
    if (!g_vehicle_pool_ptr_addr)
        return;
    char *pool = *(char **)g_vehicle_pool_ptr_addr;
    if (!pool)
        return;
    *storage = *(char **)(pool + POOL_OFF_STORAGE);
    *flags = *(unsigned char **)(pool + POOL_OFF_FLAGS);
    *count = *(int32_t *)(pool + POOL_OFF_SIZE);
    if (!*storage || !*flags || *count < 0 || *count > 110)
        *count = (*count > 0 && *count <= 200) ? *count : 0;
}

static int vehicle_occupied(void *veh)
{
    char *p = (char *)veh;
    if (*(void **)(p + OFF_CVEHICLE_PDRIVER))
        return 1;
    for (int i = 0; i < 8; i++) {
        if (*(void **)(p + OFF_CVEHICLE_PPASSENGERS + i * 8))
            return 1;
    }
    return 0;
}

static void scan_vehicles_near(CVector pos, float radius, int *has_any, int *has_hunter)
{
    *has_any = 0;
    *has_hunter = 0;
    char *storage;
    unsigned char *flags;
    int count;
    vehicle_pool_info(&storage, &flags, &count);
    if (!storage || !flags)
        return;
    float r2 = radius * radius;
    for (int i = 0; i < count; i++) {
        if (flags[i] & POOL_FLAG_IS_FREE)
            continue;
        char *veh = storage + (size_t)i * VEHICLE_POOL_SLOT_SIZE;
        CVector vp = get_ped_pos(veh, 0.0f, 0.0f, 0.0f);
        float dx = vp.x - pos.x, dy = vp.y - pos.y, dz = vp.z - pos.z;
        if (dx * dx + dy * dy + dz * dz <= r2) {
            *has_any = 1;
            int16_t model = *(int16_t *)(veh + OFF_CENTITY_MODEL);
            if (model == MODEL_HUNTER)
                *has_hunter = 1;
        }
    }
}

static int heli_space_clear(CVector pos)
{
    if (!fn_TestSphereAgainstWorld)
        return 1;
    CVector c = {pos.x, pos.y, pos.z + 9.0f};
    void *hit = fn_TestSphereAgainstWorld(c, 8.5f, NULL, true, false, false, true, false, false);
    return hit == NULL;
}

static void load_helipads(void)
{
    if (g_pads_loaded)
        return;
    g_pads_loaded = 1;
    const char *path = getenv("GTAMP_HELIPADS");
    char fallback[520];
    if (!path || !*path) {
        snprintf(fallback, sizeof(fallback), "%s/helipads.txt", g_user_dir);
        path = fallback;
    }
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\n' || *p == '\0')
            continue;
        float x, y, z;
        int model = MODEL_HUNTER;
        int n = sscanf(p, "%f %f %f %d", &x, &y, &z, &model);
        if (n < 3)
            continue;
        if (g_num_pads >= 24)
            break;
        g_pads[g_num_pads].x = x;
        g_pads[g_num_pads].y = y;
        g_pads[g_num_pads].z = z;
        g_pads[g_num_pads].model = model > 0 ? model : MODEL_HUNTER;
        g_pads[g_num_pads].next_try = 0.0;
        g_num_pads++;
    }
    fclose(f);
    if (g_num_pads > 0)
        log_msg("loaded %d helicopter pad(s) from %s", g_num_pads, path);
}

static void load_carparks(void)
{
    if (g_carparks_loaded)
        return;
    g_carparks_loaded = 1;
    const char *path = getenv("GTAMP_CARPARKS");
    char fallback[520];
    if (!path || !*path) {
        snprintf(fallback, sizeof(fallback), "%s/carpark_roofs.txt", g_user_dir);
        path = fallback;
    }
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\n' || *p == '\0')
            continue;
        float x, y, zref;
        int n = sscanf(p, "%f %f %f", &x, &y, &zref);
        if (n < 3)
            continue;
        if (g_num_carparks >= 32)
            break;
        g_carparks[g_num_carparks].x = x;
        g_carparks[g_num_carparks].y = y;
        g_carparks[g_num_carparks].zref = zref;
        g_carparks[g_num_carparks].next_try = 0.0;
        g_num_carparks++;
    }
    fclose(f);
    if (g_num_carparks > 0)
        log_msg("loaded %d multistorey car park roof candidate(s) from %s", g_num_carparks, path);
}

static void *spawn_heli_at(CVector pos, int model)
{
    if (!fn_CVehicle_new || !fn_CHeli_ctor)
        return NULL;
    if (!request_model_async(model))
        return NULL;
    void *veh = fn_CVehicle_new(0x4000);
    if (!veh)
        return NULL;
    fn_CHeli_ctor(veh, model, 3);  // PARKED_VEHICLE
    // Hunter has no vanilla passenger slot (max 0); allow one crew/passenger seat.
    *(unsigned char *)((char *)veh + OFF_CVEHICLE_MAXPASSENGERS) = 1;
    fn_CPlaceable_SetPosition(veh, &pos);
    if (fn_CPlaceable_SetOrientation)
        fn_CPlaceable_SetOrientation(veh, 0.0f, 0.0f, 0.0f);
    if (fn_CEntity_SetStatus)
        fn_CEntity_SetStatus(veh, 4);  // STATUS_ABANDONED
    if (fn_CVehicle_SetCarDoorLocks)
        fn_CVehicle_SetCarDoorLocks(veh, 1);  // CARLOCK_UNLOCKED
    if (fn_CVehicle_SetVehicleCreatedBy)
        fn_CVehicle_SetVehicleCreatedBy(veh, 1);  // parked vehicle, like CCarGenerator
    fn_CWorld_Add(veh);
    return veh;
}

static void *spawn_tank_at(CVector pos)
{
    if (!fn_CVehicle_new || !fn_CAutomobile_ctor)
        return NULL;
    if (!request_model_async(MODEL_RHINO))
        return NULL;
    void *veh = fn_CVehicle_new(0x4000);
    if (!veh)
        return NULL;
    fn_CAutomobile_ctor(veh, MODEL_RHINO, 3, 1);
    // Give the Rhino one passenger seat so an ally can ride along.
    *(unsigned char *)((char *)veh + OFF_CVEHICLE_MAXPASSENGERS) = 1;
    fn_CPlaceable_SetPosition(veh, &pos);
    if (fn_CPlaceable_SetOrientation)
        fn_CPlaceable_SetOrientation(veh, 0.0f, 0.0f, 0.0f);
    if (fn_CEntity_SetStatus)
        fn_CEntity_SetStatus(veh, 4);
    if (fn_CVehicle_SetCarDoorLocks)
        fn_CVehicle_SetCarDoorLocks(veh, 1);
    if (fn_CVehicle_SetVehicleCreatedBy)
        fn_CVehicle_SetVehicleCreatedBy(veh, 1);
    fn_CWorld_Add(veh);
    if (fn_CAutomobile_PlaceOnRoadProperly)
        fn_CAutomobile_PlaceOnRoadProperly(veh);
    return veh;
}

static int ped_in_vehicle(void *ped)
{
    return ped && *(void **)((char *)ped + OFF_CPED_MYVEHICLE) != NULL;
}

static int ped_pool_ptr_valid(void *target)
{
    if (!target || !g_ped_pool_ptr_addr)
        return 0;
    char *pool = *(char **)g_ped_pool_ptr_addr;
    if (!pool)
        return 0;
    char *storage = *(char **)(pool + 0);
    unsigned char *flags = *(unsigned char **)(pool + 8);
    int count = *(int32_t *)(pool + 16);
    if (!storage || !flags || count <= 0 || count > 140)
        return 0;
    for (int i = 0; i < count; i++) {
        if (flags[i] & 0x80)
            continue;
        if ((void *)(storage + (size_t)i * PED_POOL_SLOT_SIZE) == target)
            return 1;
    }
    return 0;
}

static int ped_is_valid_for_boarding(void *ped)
{
    if (!ped_pool_ptr_valid(ped))
        return 0;
    if (!fn_FindPlayerPed || ped == fn_FindPlayerPed(0))
        return 0;
    uint32_t eflags = *(uint32_t *)((char *)ped + 40);
    if (eflags & 0x800u)  // CEntity::m_nFlags.bRemoveFromWorld
        return 0;
    int16_t model = *(int16_t *)((char *)ped + 46);
    if (!((model >= 190 && model <= 195) || (model >= 105 && model <= 107)))
        return 0;
    if (*(float *)((char *)ped + OFF_CPED_HEALTH) <= 0.0f)
        return 0;
    void *myveh = *(void **)((char *)ped + OFF_CPED_MYVEHICLE);
    if (myveh)
        return 0;
    return 1;
}

static void *find_nearby_gf(CVector center, float maxdist)
{
    if (!g_ped_pool_ptr_addr)
        return NULL;
    char *pool = *(char **)g_ped_pool_ptr_addr;
    if (!pool)
        return NULL;
    char *storage = *(char **)(pool + 0);
    unsigned char *flags = *(unsigned char **)(pool + 8);
    int count = *(int32_t *)(pool + 16);
    if (!storage || !flags || count <= 0 || count > 140)
        return NULL;
    float bestd = maxdist * maxdist;
    void *best = NULL;
    for (int i = 0; i < count; i++) {
        if (flags[i] & 0x80)
            continue;
        char *ped = storage + (size_t)i * PED_POOL_SLOT_SIZE;
        int16_t model = *(int16_t *)(ped + OFF_CENTITY_MODEL);
        if (model < 190 || model > 195)  // COPGRL3..GANGRL3 girlfriend models
            continue;
        if (*(float *)(ped + OFF_CPED_HEALTH) <= 0.0f)
            continue;
        if (ped_in_vehicle(ped))
            continue;
        if (*(uint32_t *)(ped + 40) & 0x800u)
            continue;
        CVector p = get_ped_pos(ped, 0, 0, 0);
        float dx = p.x - center.x, dy = p.y - center.y, dz = p.z - center.z;
        float d = dx * dx + dy * dy + dz * dz;
        if (d < bestd) { bestd = d; best = ped; }
    }
    return best;
}

static int find_free_passenger_seat(void *veh, int *seat_out)
{
    int maxp = *(unsigned char *)((char *)veh + OFF_CVEHICLE_MAXPASSENGERS);
    if (maxp > 8) maxp = 8;
    for (int i = 0; i < maxp; i++) {
        if (*(void **)((char *)veh + OFF_CVEHICLE_PPASSENGERS + i * 8) == NULL) {
            *seat_out = i;
            return 1;
        }
    }
    return 0;
}

static int board_ped_as_passenger(void *veh, void *ped, int seat)
{
    if (!veh || !ped || ped_in_vehicle(ped))
        return 0;
    if (!ped_is_valid_for_boarding(ped))
        return 0;
    if (!fn_CTask_new || !fn_SetInPassengerCtor || !fn_SetInPassengerProcess)
        return 0;
    // Stop any old combat/AI task before warping in; otherwise a leftover task can
    // immediately try to leave the car and corrupt the task/animation state.
    {
        void *intel = *(void **)((char *)ped + OFF_CPED_INTEL);
        if (intel && fn_ClearTasks)
            fn_ClearTasks(intel, true, true);
    }
    // door ids: CAR_DOOR_RF=8 -> seat0, CAR_DOOR_LR=11 -> seat1, CAR_DOOR_RR=9 -> seat2;
    // other doors map to "any free seat" (-1) in ComputePassengerIndexFromCarDoor.
    int door = seat == 0 ? 8 : seat == 1 ? 11 : seat == 2 ? 9 : 10;
    void *task = fn_CTask_new(0x40);
    if (!task)
        return 0;
    fn_SetInPassengerCtor(task, veh, door, NULL);
    if (fn_SetInPassengerWarp)
        fn_SetInPassengerWarp(task);
    unsigned char ok = fn_SetInPassengerProcess ? fn_SetInPassengerProcess(task, ped) : 0;
    if (fn_SetInPassengerDelete)
        fn_SetInPassengerDelete(task);
    int in = ped_in_vehicle(ped) && (void *)(*(void **)((char *)ped + OFF_CPED_MYVEHICLE)) == veh;
    // for seat>=3 AddPassenger(any) chooses the first free seat; success if ped is now a passenger
    if (!in && seat < 8) {
        for (int i = 0; i < 8; i++)
            if (*(void **)((char *)veh + OFF_CVEHICLE_PPASSENGERS + i * 8) == ped)
                in = 1;
    }
    (void)ok;
    // CTaskSimpleCarDrive (added by ProcessPed) positions the passenger at its proper
    // seat each tick, including the bike pillion, so no direct SetPedPosition call needed.
    return in;
}

static void auto_board_vehicle(void *veh, const struct LocalState *st, int guarantee)
{
    if (!veh || !st)
        return;
    // Motorcycles/BMX have no passenger slot in their model data; give them one so a
    // gang member (or girlfriend) can ride pillion instead of running alongside.
    if (fn_CVehicle_GetBaseVehicleType) {
        int vt = fn_CVehicle_GetBaseVehicleType(veh);
        if ((vt == 10 /*BIKE*/ || vt == 11 /*BMX*/) &&
            *(unsigned char *)((char *)veh + OFF_CVEHICLE_MAXPASSENGERS) == 0) {
            *(unsigned char *)((char *)veh + OFF_CVEHICLE_MAXPASSENGERS) = 1;
        }
    }
    CVector vp = get_ped_pos(veh, st->x, st->y, st->z);
    int seat;
    if (!find_free_passenger_seat(veh, &seat))
        return;
    // Girlfriend near the vehicle gets in first.
    void *gf = find_nearby_gf(vp, 18.0f);
    if (gf && find_free_passenger_seat(veh, &seat)) {
        if (board_ped_as_passenger(veh, gf, seat))
            log_msg("girlfriend boarded vehicle first (passenger seat %d)", seat);
    }
    // Then friendly green Grove gang members (up to 3, limited by available seats).
    void *chosen[MAX_GANG];
    int nchosen = 0;
    for (int k = 0; k < 3; k++) {
        void *best = NULL;
        float bestd = 1e30f;
        for (int i = 0; i < MAX_GANG; i++) {
            if (!g_allies[i].used || !g_allies[i].ped || g_allies[i].drops_done)
                continue;
            if (npc_health(g_allies[i].ped) <= 0.0f || ped_in_vehicle(g_allies[i].ped))
                continue;
            int already = 0;
            for (int j = 0; j < nchosen; j++)
                if (chosen[j] == g_allies[i].ped) already = 1;
            if (already)
                continue;
            CVector p = get_ped_pos(g_allies[i].ped, g_allies[i].lx, g_allies[i].ly, g_allies[i].lz);
            float dx = p.x - vp.x, dy = p.y - vp.y, dz = p.z - vp.z;
            float d = dx * dx + dy * dy + dz * dz;
            // prefer recruited allies on ties
            if (!g_allies[i].recruited) d += 1000000.0f;
            if (d < bestd) { bestd = d; best = g_allies[i].ped; }
        }
        if (!best)
            break;
        if (!guarantee && bestd > 40.0f * 40.0f)
            break;
        chosen[nchosen++] = best;
    }
    for (int k = 0; k < nchosen; k++) {
        if (!find_free_passenger_seat(veh, &seat))
            break;
        if (board_ped_as_passenger(veh, chosen[k], seat)) {
            log_msg("friendly gang member boarded vehicle (passenger seat %d)", seat);
        } else {
            break;
        }
    }
}

static void handle_vehicle_alt_fire(void *local_ped)
{
    if (!local_ped || !fn_FindPlayerVehicle || !fn_CPad_GetPad || !fn_CPad_GetCarGunFired)
        return;
    void *veh = fn_FindPlayerVehicle(0, false);
    if (!veh)
        return;
    void *pad = fn_CPad_GetPad(0);
    if (!pad)
        return;
    int fired = fn_CPad_GetCarGunFired(pad);
    if (fired != 2)  // 2 = VEHICLE_FIREWEAPON_ALT (LeftShoulder1 / LCTRL)
        return;
    int model = (int)*(int16_t *)((char *)veh + OFF_CENTITY_MODEL);
    void *drv = *(void **)((char *)veh + OFF_CVEHICLE_PDRIVER);
    if (model == MODEL_HUNTER) {
        // mounted minigun: works for pilot/driver and passenger; rate limited by game
        if (fn_CVehicle_FirePlaneGuns)
            fn_CVehicle_FirePlaneGuns(veh);
    } else if (model == MODEL_RHINO) {
        // driver cannon already handled by CAutomobile::TankControl on alt fire;
        // let a passenger fire the forward mounted machine guns instead
        if (drv && drv != local_ped && fn_CVehicle_FireFixedMachineGuns)
            fn_CVehicle_FireFixedMachineGuns(veh);
    }
}

static int count_model_present(CVector pos, float radius, int model)
{
    char *storage;
    unsigned char *flags;
    int count;
    vehicle_pool_info(&storage, &flags, &count);
    if (!storage || !flags)
        return 0;
    float r2 = radius * radius;
    int n = 0;
    for (int i = 0; i < count; i++) {
        if (flags[i] & POOL_FLAG_IS_FREE)
            continue;
        char *veh = storage + (size_t)i * VEHICLE_POOL_SLOT_SIZE;
        if (*(int16_t *)(veh + OFF_CENTITY_MODEL) != model)
            continue;
        CVector vp = get_ped_pos(veh, 0, 0, 0);
        float dx = vp.x - pos.x, dy = vp.y - pos.y, dz = vp.z - pos.z;
        if (dx * dx + dy * dy + dz * dz <= r2)
            n++;
    }
    return n;
}

static int scan_model_present(CVector pos, float radius, int model)
{
    return count_model_present(pos, radius, model) > 0;
}

static void load_big_open_spaces(void)
{
    if (g_bigspaces_loaded)
        return;
    g_bigspaces_loaded = 1;
    const char *path = getenv("GTAMP_BIG_OPEN_SPACES");
    char fallback[520];
    if (!path || !*path) {
        snprintf(fallback, sizeof(fallback), "%s/big_open_spaces.txt", g_user_dir);
        path = fallback;
    }
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\n' || *p == '\0')
            continue;
        float x, y, zref;
        char name[40] = "BigOpen";
        int n = sscanf(p, "%f %f %f %39s", &x, &y, &zref, name);
        if (n < 3)
            continue;
        if (g_num_bigspaces >= MAX_BIGSPACES)
            break;
        g_bigspaces[g_num_bigspaces].x = x;
        g_bigspaces[g_num_bigspaces].y = y;
        g_bigspaces[g_num_bigspaces].zref = zref;
        snprintf(g_bigspaces[g_num_bigspaces].name, sizeof(g_bigspaces[g_num_bigspaces].name), "%s", name);
        g_bigspaces[g_num_bigspaces].next_try = 0.0;
        g_bigspaces[g_num_bigspaces].next_tank = 0.0;
        g_num_bigspaces++;
    }
    fclose(f);
    if (g_num_bigspaces > 0)
        log_msg("loaded %d big open space(s) from %s", g_num_bigspaces, path);
}

static int find_big_space_spot(const struct BigSpace *bs, int heli, CVector *out)
{
    for (int r = 0; r <= 52; r += 2) {
        int steps = r == 0 ? 1 : 16;
        for (int a = 0; a < steps; a++) {
            float ang = ((float)a / (float)steps) * 6.2831853f + (float)r * 0.31f;
            float x = bs->x + cosf(ang) * (float)r;
            float y = bs->y + sinf(ang) * (float)r;
            bool found = false;
            float z = ground_z_at(x, y, bs->zref, &found);
            if (!found || z > 800.0f || z < -10.0f)
                continue;
            CVector c = {x, y, z};
            if (is_near_road(c, 3.0f))
                continue;
            if (heli) {
                if (!is_open_heli_spot(c, 0))
                    continue;
            } else {
                if (!is_tank_spot_valid(c, 0))
                    continue;
            }
            int any = 0, hun = 0;
            scan_vehicles_near(c, heli ? 10.0f : 5.0f, &any, &hun);
            if (any)
                continue;
            *out = c;
            return 1;
        }
    }
    return 0;
}

static void update_big_open_spaces(const struct LocalState *st, double now)
{
    load_big_open_spaces();
    if (now - g_last_bigspace_check < 2.0)
        return;
    g_last_bigspace_check = now;
    for (int i = 0; i < g_num_bigspaces; i++) {
        struct BigSpace *bs = &g_bigspaces[i];
        float pdx = bs->x - st->x, pdy = bs->y - st->y;
        if (pdx * pdx + pdy * pdy > 180.0f * 180.0f)
            continue;
        if (now < bs->next_try)
            continue;
        CVector anchor = {bs->x, bs->y, bs->zref};
        int hunters = count_model_present(anchor, 75.0f, MODEL_HUNTER);
        int has_rhino = scan_model_present(anchor, 32.0f, MODEL_RHINO);
        int spawned_any = 0;
        if (hunters < MAX_HELIS_PER_BIG_SPACE) {
            CVector hp;
            if (find_big_space_spot(bs, 1, &hp)) {
                CVector spawn = {hp.x, hp.y, hp.z + 0.65f};
                void *v = spawn_heli_at(spawn, MODEL_HUNTER);
                if (v) {
                    hunters++;
                    log_msg("spawned green attack helicopter %d/%d in %s car park/open space at %.1f %.1f %.1f (clearance/road/poles ok)", hunters, MAX_HELIS_PER_BIG_SPACE, bs->name, spawn.x, spawn.y, spawn.z);
                    if (pdx * pdx + pdy * pdy < 40.0f * 40.0f)
                        auto_board_vehicle(v, st, 0);
                    spawned_any = 1;
                }
            }
        }
        if (!has_rhino) {
            // Tanks in car parks / open lots are occasional, not permanent: arm a per-lot
            // timer, then try to place one in a flat clear spot away from roads/fences/objects.
            if (bs->next_tank == 0.0) {
                bs->next_tank = now + 45.0 + (double)rnd_int(0, 75);
                log_msg("occasional car park tank timer armed for %s (next try in %.0f s)", bs->name, bs->next_tank - now);
            } else if (now >= bs->next_tank) {
                CVector tp;
                if (find_big_space_spot(bs, 0, &tp)) {
                    void *v = spawn_tank_at(tp);
                    if (v) {
                        log_msg("spawned occasional Rhino tank in %s car park/open space at %.1f %.1f %.1f (clearance/road/poles/fences ok)", bs->name, tp.x, tp.y, tp.z);
                        if (pdx * pdx + pdy * pdy < 40.0f * 40.0f)
                            auto_board_vehicle(v, st, 0);
                        bs->next_tank = now + 150.0 + (double)rnd_int(0, 150);
                        spawned_any = 1;
                    } else {
                        bs->next_tank = now + 12.0;
                    }
                } else {
                    bs->next_tank = now + 12.0;
                }
            }
        } else {
            bs->next_tank = now + 150.0 + (double)rnd_int(0, 150);
        }
        bs->next_try = now + (spawned_any ? 2.5 : 8.0);
    }
}

static void update_heli_pads(const struct LocalState *st, double now)
{
    load_helipads();
    load_carparks();
    if (now - g_last_heli_check < 2.0)
        return;
    g_last_heli_check = now;
    // Note: do not delete or convert standard helicopters in the vehicle pool. Removing
    // live CHeli objects (or changing their model in place) can leave the game with stale
    // vehicle/camera/script state; attack helis are spawned in a clear spot nearby instead.

    for (int i = 0; i < g_num_pads; i++) {
        struct HeliPad *pad = &g_pads[i];
        if (now < pad->next_try)
            continue;
        float dx = pad->x - st->x, dy = pad->y - st->y, dz = pad->z - st->z;
        if (dx * dx + dy * dy + dz * dz > 160.0f * 160.0f)
            continue;
        CVector pos = {pad->x, pad->y, pad->z};
        int has_any = 0, has_hunter = 0;
        scan_vehicles_near(pos, 14.0f, &has_any, &has_hunter);
        if (has_hunter) {
            pad->next_try = now + 8.0;
            continue;
        }
        int found_spot = 0;
        CVector spot = pos;
        if (!has_any) {
            if (heli_space_clear(pos)) {
                spot = pos;
                found_spot = 1;
            }
        } else {
            // Another (standard) helicopter/vehicle is parked here: leave it untouched
            // and place our attack helicopter at a clear spot a few metres away.
            for (int r = 12; r <= 32 && !found_spot; r += 4) {
                for (int a = 0; a < 12 && !found_spot; a++) {
                    float ang = (float)a * 0.5235988f;
                    float x = pad->x + cosf(ang) * (float)r;
                    float y = pad->y + sinf(ang) * (float)r;
                    bool gfound = false;
                    float gz = ground_z_at(x, y, pad->z + 4.0f, &gfound);
                    if (!gfound || fabsf(gz - pad->z) > 3.0f)
                        continue;
                    CVector c = {x, y, gz};
                    if (!heli_space_clear(c))
                        continue;
                    int a2 = 0, h2 = 0;
                    scan_vehicles_near(c, 10.0f, &a2, &h2);
                    if (a2)
                        continue;
                    spot = c;
                    found_spot = 1;
                }
            }
        }
        if (!found_spot) {
            pad->next_try = now + (has_any ? 8.0 : 20.0);
            continue;
        }
        CVector spawn = {spot.x, spot.y, spot.z + 0.65f};
        void *veh = spawn_heli_at(spawn, pad->model);
        if (veh) {
            pad->next_try = now + 20.0;
            log_msg("spawned green attack helicopter (%d) on helipad %d at %.1f %.1f %.1f%s", pad->model, i, spawn.x, spawn.y, spawn.z,
                    has_any ? " (beside a parked standard vehicle; left untouched)" : "");
        } else {
            pad->next_try = now + 3.0;
        }
    }

    for (int i = 0; i < g_num_carparks; i++) {
        struct Carpark *cp = &g_carparks[i];
        if (now < cp->next_try)
            continue;
        float dx = cp->x - st->x, dy = cp->y - st->y;
        if (dx * dx + dy * dy > 160.0f * 160.0f)
            continue;
        bool found = false;
        float roofz = ground_z_at(cp->x, cp->y, cp->zref, &found);
        if (!found || roofz > cp->zref - 0.5f || roofz < -100.0f) {
            cp->next_try = now + 20.0;
            continue;
        }
        CVector roof = {cp->x, cp->y, roofz};
        int has_any = 0, has_hunter = 0;
        scan_vehicles_near(roof, 10.0f, &has_any, &has_hunter);
        if (has_hunter) {
            cp->next_try = now + 10.0;
            continue;
        }
        if (has_any) {
            cp->next_try = now + 8.0;
            continue;
        }
        if (!heli_space_clear(roof)) {
            cp->next_try = now + 25.0;
            continue;
        }
        CVector spawn = {cp->x, cp->y, roofz + 0.65f};
        void *veh = spawn_heli_at(spawn, MODEL_HUNTER);
        if (veh) {
            cp->next_try = now + 25.0;
            log_msg("spawned green attack helicopter on multistorey car park roof at %.1f %.1f %.1f (clearance ok)", spawn.x, spawn.y, spawn.z);
        } else {
            cp->next_try = now + 3.0;
        }
    }

    // Green attack helicopter in an open space near the player: not on/near a road (car path
    // nodes within 12 m rejected), not near light poles/objects/buildings (sphere clearance),
    // flat open ground around the footprint.
    if (st->z < 800.0f) {
        if (g_next_open_heli == 0.0)
            g_next_open_heli = now + 18.0;
        if (now >= g_next_open_heli) {
            CVector near_center = {st->x, st->y, st->z};
            if (count_model_present(near_center, 160.0f, MODEL_HUNTER) >= MAX_NEARBY_HUNTERS) {
                g_next_open_heli = now + 10.0;
                return;
            }
            CVector found = {0, 0, 0};
            int got = 0;
            for (int tries = 0; tries < 80; tries++) {
                float ang = rnd_float() * 6.2831853f;
                float dist = 25.0f + rnd_float() * 125.0f;
                float x = st->x + cosf(ang) * dist;
                float y = st->y + sinf(ang) * dist;
                bool gfound = false;
                float z = ground_z_at(x, y, st->z + 4.0f, &gfound);
                if (!gfound || z > 800.0f || fabsf(z - st->z) > 25.0f)
                    continue;
                CVector cand = {x, y, z};
                if (!is_open_heli_spot(cand, 1))
                    continue;
                int any = 0, hun = 0;
                scan_vehicles_near(cand, 12.0f, &any, &hun);
                if (any)
                    continue;
                found = cand;
                got = 1;
                break;
            }
            if (got) {
                CVector spawn = {found.x, found.y, found.z + 0.65f};
                void *v = spawn_heli_at(spawn, MODEL_HUNTER);
                if (v) {
                    g_next_open_heli = now + 22.0 + (float)rnd_int(0, 14);
                    log_msg("spawned green attack helicopter in open space at %.1f %.1f %.1f (not near road/light poles, clearance ok)", spawn.x, spawn.y, spawn.z);
                } else {
                    g_next_open_heli = now + 3.0;
                }
            } else {
                g_next_open_heli = now + 8.0;
            }
        }
    }
}

static void update_tanks(const struct LocalState *st, double now, int pstate)
{
    (void)st;
    if (pstate != 0)
        return;
    if (g_next_tank == 0.0) {
        g_next_tank = now + 600.0;
        log_msg("tank spawn timer armed: next Rhino in 10 minutes");
    }
    if (now >= g_next_tank) {
        g_next_tank = now + 600.0;
        g_pending_tank++;
        log_msg("10-minute tank spawn queued (Rhino)");
    }
}

// ---- churches (family members around, safe zone clearing wanted level) ----
static void load_churches(void)
{
    if (g_churches_loaded)
        return;
    g_churches_loaded = 1;
    const char *path = getenv("GTAMP_CHURCHES");
    char fallback[520];
    if (!path || !*path) {
        snprintf(fallback, sizeof(fallback), "%s/churches.txt", g_user_dir);
        path = fallback;
    }
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\n' || *p == '\0')
            continue;
        float x, y, z;
        if (sscanf(p, "%f %f %f", &x, &y, &z) < 3)
            continue;
        if (g_num_churches >= 16)
            break;
        g_churches[g_num_churches].x = x;
        g_churches[g_num_churches].y = y;
        g_churches[g_num_churches].z = z;
        g_church_spawned[g_num_churches] = 0;
        g_num_churches++;
    }
    fclose(f);
    if (g_num_churches > 0)
        log_msg("loaded %d church location(s) from %s", g_num_churches, path);
}

static int find_nearest_church(CVector pos, float *out_dist)
{
    int best = -1;
    float bestd = 1e30f;
    for (int i = 0; i < g_num_churches; i++) {
        float dx = g_churches[i].x - pos.x, dy = g_churches[i].y - pos.y, dz = g_churches[i].z - pos.z;
        float d = dx * dx + dy * dy + dz * dz;
        if (d < bestd) { bestd = d; best = i; }
    }
    if (out_dist)
        *out_dist = sqrtf(bestd);
    return best;
}

static void queue_church_family(int church_idx, int count)
{
    if (church_idx < 0 || church_idx >= g_num_churches)
        return;
    for (int i = 0; i < 16; i++) {
        if (g_church_jobs[i].active) {
            float dx = g_church_jobs[i].x - g_churches[church_idx].x;
            float dy = g_church_jobs[i].y - g_churches[church_idx].y;
            if (dx * dx + dy * dy < 4.0f) {
                g_church_jobs[i].remaining += count;
                return;
            }
        }
    }
    for (int i = 0; i < 16; i++) {
        if (!g_church_jobs[i].active) {
            g_church_jobs[i].active = 1;
            g_church_jobs[i].remaining = count;
            g_church_jobs[i].x = g_churches[church_idx].x;
            g_church_jobs[i].y = g_churches[church_idx].y;
            g_church_jobs[i].z = g_churches[church_idx].z;
            log_msg("queued %d green Grove family member(s) around church %d at %.1f %.1f %.1f", count, church_idx,
                    g_churches[church_idx].x, g_churches[church_idx].y, g_churches[church_idx].z);
            return;
        }
    }
}

static void update_church_systems(const struct LocalState *st, void *ped, double now, int pstate)
{
    load_churches();
    if (!st->ready || !ped)
        return;
    if (pstate != 0)
        return;
    CVector pp = {st->x, st->y, st->z};
    int near_idx = -1;
    float ndist = 1e30f;
    int in_safe = 0;
    for (int i = 0; i < g_num_churches; i++) {
        float dx = pp.x - g_churches[i].x, dy = pp.y - g_churches[i].y;
        float dz = pp.z - g_churches[i].z;
        float d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d < ndist) { ndist = d; near_idx = i; }
        if (d < 35.0f)
            in_safe = 1;
    }
    if (in_safe) {
        if (!g_in_church_safe) {
            g_in_church_safe = 1;
            log_msg("entered church safe zone: wanted level being removed");
        }
        if (now - g_last_wanted_clear >= 0.5) {
            g_last_wanted_clear = now;
            if (fn_CPlayerPed_SetWantedLevel)
                fn_CPlayerPed_SetWantedLevel(ped, 0);
        }
    } else {
        g_in_church_safe = 0;
    }
    if (!g_auto_session_started && g_outdoor_since > 0.0 && now - g_outdoor_since >= 3.0 && now - g_in_game_since >= 3.5) {
        g_auto_session_started = 1;
        int freeF = MAX_ACTIVE_FAMILY - family_reserved();
        int toChurch = 0, toPlayer = 0;
        if (freeF > 0 && near_idx >= 0 && ndist < 180.0f && !g_church_spawned[near_idx]) {
            g_church_spawned[near_idx] = 1;
            toChurch = freeF > 2 ? 2 : freeF;
            freeF -= toChurch;
        }
        toPlayer = freeF;
        if (toChurch > 0)
            queue_church_family(near_idx, toChurch);
        if (toPlayer > 0)
            g_pending_allies += toPlayer;
        g_next_family_wave = now + 60.0;
        if (g_next_enemy_wave == 0.0)
            g_next_enemy_wave = now + 60.0;
        log_msg("initial family spawn: queued %d near player + %d near church (active cap %d per gang)",
                toPlayer, toChurch, MAX_ACTIVE_FAMILY);
    }
    if (g_auto_session_started && now >= g_next_family_wave) {
        g_next_family_wave = now + 60.0;
        int freeF = MAX_ACTIVE_FAMILY - family_reserved();
        if (freeF > 0) {
            int toChurch = 0, toPlayer = 0;
            if (near_idx >= 0 && !g_church_spawned[near_idx] && ndist < 200.0f) {
                g_church_spawned[near_idx] = 1;
                toChurch = freeF > 2 ? 2 : freeF;
                freeF -= toChurch;
            }
            toPlayer = freeF;
            if (toChurch > 0)
                queue_church_family(near_idx, toChurch);
            if (toPlayer > 0)
                g_pending_allies += toPlayer;
            log_msg("minute family wave: queued %d near player + %d near church (alive/pending cap %d)",
                    toPlayer, toChurch, MAX_ACTIVE_FAMILY);
        }
    }
}

static void write_action_result(const char *line)
{
    if (!g_user_dir[0])
        return;
    char path[520], tmp[540];
    snprintf(path, sizeof(path), "%s/gtamp_action.result", g_user_dir);
    snprintf(tmp, sizeof(tmp), "%s/gtamp_action.result.tmp", g_user_dir);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return;
    fprintf(f, "%s\n", line);
    fclose(f);
    rename(tmp, path);
}

static void process_pending_spawns(const struct LocalState *st, double now)
{
    (void)now;
    if (!st->ready)
        return;
    CVector center = {st->x, st->y, st->z};
    // Pace pedestrian spawns: at most one NPC every 0.3 s and never indoors, so the render/
    // shadow systems never receive a burst of new ped clumps in a single frame.
    if (now >= g_next_ped_spawn_time) {
        int did = 0;
        if (g_pending_allies > 0) {
            int r = spawn_ally_near(center);
            if (r == 1) { g_pending_allies--; did = 1; }
            else if (r == 0) { g_pending_allies = 0; }
        }
        if (!did) {
            int cj = -1;
            for (int i = 0; i < 16; i++) {
                if (!g_church_jobs[i].active || g_church_jobs[i].remaining <= 0)
                    continue;
                float dx = center.x - g_church_jobs[i].x, dy = center.y - g_church_jobs[i].y;
                if (dx * dx + dy * dy < 220.0f * 220.0f) { cj = i; break; }
            }
            if (cj >= 0) {
                CVector c = {g_church_jobs[cj].x, g_church_jobs[cj].y, g_church_jobs[cj].z};
                int r = spawn_ally_at(c, 1, 0);
                if (r == 1) { g_church_jobs[cj].remaining--; did = 1; }
                else if (r == 0) { g_church_jobs[cj].remaining = 0; }
                if (g_church_jobs[cj].remaining <= 0)
                    memset(&g_church_jobs[cj], 0, sizeof(g_church_jobs[cj]));
            }
        }
        if (!did && g_pending_enemies > 0) {
            int r = spawn_enemy_near(center);
            if (r == 1) { g_pending_enemies--; did = 1; }
            else if (r == 0) { g_pending_enemies = 0; }
        }
        if (did)
            g_next_ped_spawn_time = now + 0.30;
    }
    if (g_pending_tank > 0) {
        if (!fn_CStreaming_HasModelLoaded || !fn_CStreaming_HasModelLoaded(MODEL_RHINO)) {
            if (fn_CStreaming_RequestModel)
                fn_CStreaming_RequestModel(MODEL_RHINO, 26);
            // wait for streaming to finish loading the Rhino model
        } else {
            CVector tp;
            if (find_police_tank_spot(center, &tp)) {
                void *tv = spawn_tank_at(tp);
                if (tv) {
                    g_pending_tank--;
                    log_msg("spawned Rhino tank in police station garage/open bay at %.1f %.1f %.1f (road/pole clearance ok)", tp.x, tp.y, tp.z);
                }
            } else {
                g_pending_tank = 0;
                log_msg("no open police station garage spot found for Rhino tank; will retry next 10-minute cycle");
            }
        }
    }
    if (g_pending_heli && spawn_heli_at) {
        int ready = 0;
        if (fn_CStreaming_HasModelLoaded && fn_CStreaming_HasModelLoaded(MODEL_HUNTER))
            ready = 1;
        else if (fn_CStreaming_RequestModel)
            fn_CStreaming_RequestModel(MODEL_HUNTER, 26);
        if (ready) {
            CVector p = {st->x + 6.0f, st->y + 6.0f, st->z + 1.0f};
            void *v = spawn_heli_at(p, MODEL_HUNTER);
            if (v) {
                log_msg("spawned armed Hunter helicopter near player at %.1f %.1f %.1f", p.x, p.y, p.z);
                auto_board_vehicle(v, st, 0);
                g_pending_heli = 0;
            }
        }
    }
}

static double g_last_action_check = 0.0;
static int buy_custom_car_upgrade(const char *cmd, int amount, char *result, size_t rsz);

static void poll_action_command(const struct LocalState *st, double now)
{
    if (now - g_last_action_check < 0.2)
        return;
    g_last_action_check = now;
    if (!g_user_dir[0])
        return;
    char path[512];
    snprintf(path, sizeof(path), "%s/gtamp_action.cmd", g_user_dir);
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char buf[512];
    buf[0] = 0;
    if (!fgets(buf, sizeof(buf), f)) {
        fclose(f);
        unlink(path);
        return;
    }
    fclose(f);
    unlink(path);
    char cmd[24] = "", mode[24] = "", token[64] = "";
    long amount = 0;
    int n = sscanf(buf, "%23s %ld %23s %63s", cmd, &amount, mode, token);
    if (n < 3) {
        if (strcmp(cmd, "loot") != 0 && strcmp(cmd, "clear") != 0 && strcmp(cmd, "heli") != 0) {
            write_action_result("error bad_command -");
            return;
        }
    }
    char result[256];
    if (!st->ready) {
        snprintf(result, sizeof(result), "error not_in_game %s", token[0] ? token : "-");
        write_action_result(result);
        return;
    }
    CVector center = {st->x, st->y, st->z};
    if (!strcmp(cmd, "recruit")) {
        int want = (int)(amount > 0 ? amount : 1);
        if (want > MAX_GANG) want = MAX_GANG;
        int freeF = MAX_ACTIVE_FAMILY - family_reserved();
        if (want > freeF) want = freeF;
        if (want <= 0) {
            snprintf(result, sizeof(result), "error family_cap_reached %s", token[0] ? token : "-");
            write_action_result(result);
            return;
        }
        g_pending_allies += want;
        int freeE = MAX_ACTIVE_ENEMIES - enemy_reserved();
        if (freeE > 0)
            g_pending_enemies += freeE;
        g_next_enemy_wave = now + 60.0;
        snprintf(result, sizeof(result), "ok recruit queued %d allies alive %d token %s", g_pending_allies, alive_count(g_allies, MAX_GANG), token[0] ? token : "-");
        write_action_result(result);
        log_msg("recruit command: queued %d allies (%d pending)", want, g_pending_allies);
    } else if (!strcmp(cmd, "enemy")) {
        int want = (int)(amount > 0 ? amount : 1);
        if (want > MAX_ENEMIES) want = MAX_ENEMIES;
        int freeE = MAX_ACTIVE_ENEMIES - enemy_reserved();
        if (want > freeE) want = freeE;
        if (want <= 0) {
            snprintf(result, sizeof(result), "error enemy_cap_reached %s", token[0] ? token : "-");
            write_action_result(result);
            return;
        }
        g_pending_enemies += want;
        snprintf(result, sizeof(result), "ok enemy queued %d alive %d token %s", g_pending_enemies, alive_count(g_enemies, MAX_ENEMIES), token[0] ? token : "-");
        write_action_result(result);
    } else if (!strcmp(cmd, "loot")) {
        CVector p = random_ground_pos(center, 6.0f, 18.0f);
        spawn_weapon_pickup(p, WEAPON_MICRO_UZI, 120, PICKUP_TYPE_ONCE_TIMEOUT_SLOW);
        spawn_armour_pickup((CVector){p.x + 1.0f, p.y, p.z}, PICKUP_TYPE_ONCE_TIMEOUT_SLOW);
        spawn_money_pickup((CVector){p.x - 1.0f, p.y + 0.6f, p.z}, 1000);
        snprintf(result, sizeof(result), "ok loot spawned at %.1f %.1f %.1f token %s", p.x, p.y, p.z, token[0] ? token : "-");
        write_action_result(result);
    } else if (!strcmp(cmd, "probe")) {
        load_helipads();
        load_carparks();
        int ok = 1;
        for (int i = 0; i < g_num_pads; i++) {
            CVector pp = {g_pads[i].x, g_pads[i].y, g_pads[i].z};
            int clr = heli_space_clear(pp);
            log_msg("probe helipad %d at %.1f %.1f %.1f clearance=%s", i, pp.x, pp.y, pp.z, clr ? "ok" : "blocked");
            if (!clr) ok = 0;
        }
        for (int i = 0; i < g_num_carparks; i++) {
            bool found = false;
            float rz = ground_z_at(g_carparks[i].x, g_carparks[i].y, g_carparks[i].zref, &found);
            CVector pp = {g_carparks[i].x, g_carparks[i].y, rz};
            int clr = found ? heli_space_clear(pp) : 0;
            log_msg("probe carpark %d at %.1f %.1f roof=%.2f found=%d clearance=%s", i, pp.x, pp.y, rz, found, clr ? "ok" : "blocked");
            if (!found || !clr) ok = 0;
        }
        snprintf(result, sizeof(result), "ok probe %s pads=%d carparks=%d token %s", ok ? "all_ok" : "issues", g_num_pads, g_num_carparks, token[0] ? token : "-");
        write_action_result(result);
    } else if (!strcmp(cmd, "stdheli")) {
        CVector p = {st->x + 5.0f, st->y + 5.0f, st->z + 1.0f};
        void *v = spawn_heli_at(p, 487);
        snprintf(result, sizeof(result), "ok %s standard Maverick token %s", v ? "spawned" : "queued", token[0] ? token : "-");
        write_action_result(result);
    } else if (!strcmp(cmd, "tank")) {
        g_pending_tank++;
        snprintf(result, sizeof(result), "ok tank queued %s", token[0] ? token : "-");
        write_action_result(result);
    } else if (!strcmp(cmd, "heli")) {
        // Spawn a few metres in front of the player (heading 0 = +Y) so it is easy to walk to.
        CVector p = {st->x - sinf(st->h) * 4.0f, st->y + cosf(st->h) * 4.0f, st->z + 0.65f};
        void *v = spawn_heli_at(p, MODEL_HUNTER);
        if (v)
            auto_board_vehicle(v, st, 0);
        if (!v)
            g_pending_heli = 1;
        snprintf(result, sizeof(result), "ok %s heli token %s", v ? "spawned" : "queued_requesting_model", token[0] ? token : "-");
        write_action_result(result);
    } else if (!strcmp(cmd, "die")) {
        if (fn_CGameLogic_ForceDeathRestart)
            fn_CGameLogic_ForceDeathRestart();
        snprintf(result, sizeof(result), "ok die requested %s", token[0] ? token : "-");
        write_action_result(result);
    } else if (!strcmp(cmd, "bust")) {
        if (fn_CPlayerInfo_ArrestPlayer)
            fn_CPlayerInfo_ArrestPlayer(g_players_base);
        snprintf(result, sizeof(result), "ok bust requested %s", token[0] ? token : "-");
        write_action_result(result);
    } else if (!strcmp(cmd, "armor") || !strcmp(cmd, "tyres") || !strcmp(cmd, "reinforce")) {
        char upresult[220];
        buy_custom_car_upgrade(cmd, (int)amount, upresult, sizeof(upresult));
        snprintf(result, sizeof(result), "%s %s", upresult, token[0] ? token : "-");
        write_action_result(result);
    } else if (!strcmp(cmd, "clear")) {
        destroy_all_npcs();
        snprintf(result, sizeof(result), "ok cleared %s", token[0] ? token : "-");
        write_action_result(result);
    } else {
        snprintf(result, sizeof(result), "error unknown_command %s", token[0] ? token : "-");
        write_action_result(result);
    }
}

static void update_banshee_traffic(double now)
{
    if (!g_ok)
        return;
    if (now - g_last_banshee_update < 2.0)
        return;
    g_last_banshee_update = now;
    if (!g_banshee_groups_patched && g_car_groups && g_num_car_groups) {
        static const int groups[] = {0, 1, 2, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14, 16};
        int ng = (int)(sizeof(groups) / sizeof(groups[0]));
        for (int gi = 0; gi < ng; gi++) {
            int g = groups[gi];
            if (g < 0 || g >= 34)
                continue;
            int n = (int)g_num_car_groups[g];
            if (n < 0 || n > 23)
                n = 0;
            for (int k = 0; k < 3 && n < 23; k++)
                g_car_groups[g * 23 + n++] = (uint16_t)MODEL_BANSHEE;
            g_num_car_groups[g] = (int16_t)n;
        }
        g_banshee_groups_patched = 1;
        log_msg("Banshee traffic boost: added model %d to %d general car groups", MODEL_BANSHEE, ng);
    }
    if (!g_banshee_freq_set && fn_CModelInfo_GetModelInfo && fn_CVehicleModelInfo_SetVehicleFreq) {
        void *mi = fn_CModelInfo_GetModelInfo(MODEL_BANSHEE);
        if (mi) {
            fn_CVehicleModelInfo_SetVehicleFreq(mi, 30);
            g_banshee_freq_set = 1;
            log_msg("Banshee traffic frequency boosted to 30");
        }
    }
    if (fn_CStreaming_HasModelLoaded && fn_CStreaming_HasModelLoaded(MODEL_BANSHEE)) {
        if (g_appropriate_loaded_cars) {
            int found = 0;
            for (int i = 0; i < 23; i++)
                if (g_appropriate_loaded_cars[i] == MODEL_BANSHEE)
                    found = 1;
            if (!found) {
                for (int i = 0; i < 23; i++) {
                    if (g_appropriate_loaded_cars[i] < 0) {
                        g_appropriate_loaded_cars[i] = MODEL_BANSHEE;
                        break;
                    }
                }
            }
            if (!g_banshee_in_loaded) {
                g_banshee_in_loaded = 1;
                log_msg("Banshee active in loaded appropriate traffic cars");
            }
        }
    } else {
        g_banshee_in_loaded = 0;
        if (fn_CStreaming_HasModelLoaded)
            request_model_async(MODEL_BANSHEE);
    }
}


// ---- all-car mod-shop compatibility, Banshee infinite nitro, custom armor upgrades ----
#define OFF_CVEHICLE_HEALTH 1572
#define HF_LOW_RIDER_BIT 0x02000000u
#define HF_STREET_RACER_BIT 0x04000000u
#define NITRO_INFINITE_BOOSTS 101
#define NUM_VEHICLE_UPGRADE_SLOTS 18

static void patch_all_vehicle_mods(void)
{
    if (g_all_vehicle_mods_patched)
        return;
    if (!g_mi_nitro_small || !g_mi_nitro_large || !g_mi_nitro_double ||
        !g_mi_hydraulics || !g_mi_stereo || !fn_CModelInfo_IsVehicleModelType ||
        !fn_CModelInfo_GetModelInfo || !fn_CVehicleModelInfo_GetVehicleUpgrade ||
        !fn_CVehicleModelInfo_SetVehicleUpgrade || !fn_CVehicleModelInfo_GetHandlingId ||
        !fn_HandlingGetPointer)
        return;
    int add_ids[5];
    add_ids[0] = (int)*g_mi_nitro_small;
    add_ids[1] = (int)*g_mi_nitro_large;
    add_ids[2] = (int)*g_mi_nitro_double;
    add_ids[3] = (int)*g_mi_hydraulics;
    add_ids[4] = (int)*g_mi_stereo;
    if (add_ids[0] <= 0 || add_ids[1] <= 0 || add_ids[2] <= 0 ||
        add_ids[3] <= 0 || add_ids[4] <= 0)
        return;
    int models = 0, slots_added = 0, flags_cleared = 0;
    for (int id = 0; id < 20000; id++) {
        if (fn_CModelInfo_IsVehicleModelType(id) < 0)
            continue;
        void *mi = fn_CModelInfo_GetModelInfo(id);
        if (!mi)
            continue;
        models++;
        int existing[NUM_VEHICLE_UPGRADE_SLOTS];
        for (int k = 0; k < NUM_VEHICLE_UPGRADE_SLOTS; k++)
            existing[k] = fn_CVehicleModelInfo_GetVehicleUpgrade(mi, k);
        for (int a = 0; a < 5; a++) {
            int present = 0;
            for (int k = 0; k < NUM_VEHICLE_UPGRADE_SLOTS; k++)
                if (existing[k] == add_ids[a]) { present = 1; break; }
            if (present)
                continue;
            int free_slot = -1;
            for (int k = 0; k < NUM_VEHICLE_UPGRADE_SLOTS; k++)
                if (existing[k] == -1) { free_slot = k; break; }
            if (free_slot < 0)
                break;
            fn_CVehicleModelInfo_SetVehicleUpgrade(mi, free_slot, add_ids[a]);
            existing[free_slot] = add_ids[a];
            slots_added++;
        }
        int hid = fn_CVehicleModelInfo_GetHandlingId(mi);
        if (hid >= 0) {
            char *hand = (char *)fn_HandlingGetPointer(g_mod_handling_manager, (unsigned char)hid);
            if (hand) {
                uint32_t *flags = (uint32_t *)(hand + OFF_HANDLING_DATA_FLAGS);
                uint32_t old = *flags;
                *flags &= ~(HF_LOW_RIDER_BIT | HF_STREET_RACER_BIT);
                if (old != *flags)
                    flags_cleared++;
            }
        }
    }
    if (models > 0) {
        g_all_vehicle_mods_patched = 1;
        log_msg("all-car modding enabled: %d vehicle models patched, %d upgrade slots added, %d handling entries reclassified as red-spanner/TransFender cars", models, slots_added, flags_cleared);
    }
}

static double g_last_banshee_nitro_update = 0.0;
static int g_banshee_nitro_logged = 0;

static void update_unlimited_banshee_nitro(double now)
{
    if (!g_ok)
        return;
    if (now - g_last_banshee_nitro_update < 2.0)
        return;
    g_last_banshee_nitro_update = now;
    char *storage;
    unsigned char *flags;
    int count;
    vehicle_pool_info(&storage, &flags, &count);
    if (!storage || !flags || !fn_CAutomobile_NitrousControl)
        return;
    for (int i = 0; i < count; i++) {
        if (flags[i] & POOL_FLAG_IS_FREE)
            continue;
        char *veh = storage + (size_t)i * VEHICLE_POOL_SLOT_SIZE;
        if (*(int16_t *)(veh + OFF_CENTITY_MODEL) != MODEL_BANSHEE)
            continue;
        // Set the game's own infinite-boost sentinel (101): NitrousControl never decrements
        // at that value, and HF_NOS_INSTALLED makes the normal boost controls work. Do not
        // AddVehicleUpgrade here: upgrade atomics need their model to be streamed first.
        // 1510 = CAutomobile::m_nNitroBoosts (int8), 1200 = CVehicle::hFlagsLocal;
        // 0x80000 = HF_NOS_INSTALLED. Only call the game function when this Banshee
        // does not already carry the infinite-boost sentinel, so active nitro effects
        // are never reset while driving.
        int8_t boosts = *(int8_t *)(veh + 1510);
        uint32_t vflags = *(uint32_t *)(veh + 1200);
        if (boosts != NITRO_INFINITE_BOOSTS || !(vflags & 0x80000u)) {
            fn_CAutomobile_NitrousControl(veh, NITRO_INFINITE_BOOSTS);
            if (!g_banshee_nitro_logged) {
                g_banshee_nitro_logged = 1;
                log_msg("unlimited nitrous bursts enabled for Banshees (boosts set to %d)", NITRO_INFINITE_BOOSTS);
            }
        }
    }
}

static struct CustomCarUpgrade *find_custom_car(void *veh, int create)
{
    if (!veh)
        return NULL;
    for (int i = 0; i < 16; i++)
        if (g_custom_cars[i].veh == veh)
            return &g_custom_cars[i];
    if (!create)
        return NULL;
    for (int i = 0; i < 16; i++) {
        if (!g_custom_cars[i].veh)
            return &g_custom_cars[i];
    }
    return NULL;
}

static int vehicle_ptr_alive(void *target)
{
    if (!target)
        return 0;
    char *storage;
    unsigned char *flags;
    int count;
    vehicle_pool_info(&storage, &flags, &count);
    if (!storage || !flags)
        return 0;
    for (int i = 0; i < count; i++) {
        if (flags[i] & POOL_FLAG_IS_FREE)
            continue;
        if ((void *)(storage + (size_t)i * VEHICLE_POOL_SLOT_SIZE) == target)
            return 1;
    }
    return 0;
}

static void apply_custom_car_upgrades(double now)
{
    if (now - g_last_custom_car_check < 0.25)
        return;
    g_last_custom_car_check = now;
    for (int i = 0; i < 16; i++) {
        struct CustomCarUpgrade *c = &g_custom_cars[i];
        if (!c->veh)
            continue;
        if (!vehicle_ptr_alive(c->veh)) {
            memset(c, 0, sizeof(*c));
            continue;
        }
        if (!fn_CVehicle_GetBaseVehicleType)
            continue;
        int vt = fn_CVehicle_GetBaseVehicleType(c->veh);
        if (vt != 0 && vt != 1)  // cars / monster trucks (CAutomobile-derived)
            continue;
        float *hp = (float *)((char *)c->veh + OFF_CVEHICLE_HEALTH);
        if (c->armor > 0) {
            float floor = c->armor == 1 ? 400.0f : c->armor == 2 ? 550.0f : 700.0f;
            if (*hp < floor)
                *hp = floor;
        }
        if (c->reinforced && *hp < 950.0f)
            *hp = 950.0f;
        if (c->tyres && fn_CAutomobile_FixTyre) {
            for (int w = 0; w < 4; w++)
                fn_CAutomobile_FixTyre(c->veh, w);
        }
    }
}

static int buy_custom_car_upgrade(const char *cmd, int amount, char *result, size_t rsz)
{
    void *ped = fn_FindPlayerPed ? fn_FindPlayerPed(0) : NULL;
    void *veh = (fn_FindPlayerVehicle && ped) ? fn_FindPlayerVehicle(0, false) : NULL;
    if (!veh || !ped || *(void **)((char *)veh + OFF_CVEHICLE_PDRIVER) != ped)
        return snprintf(result, rsz, "error not_driving_a_car");
    if (!fn_CVehicle_GetBaseVehicleType)
        return snprintf(result, rsz, "error upgrades_unavailable");
    int vt = fn_CVehicle_GetBaseVehicleType(veh);
    if (vt != 0 && vt != 1)
        return snprintf(result, rsz, "error cars_only");
    struct CustomCarUpgrade *c = find_custom_car(veh, 1);
    if (!c)
        return snprintf(result, rsz, "error upgrade_tracking_full");
    int cost = 0;
    const char *kind = cmd;
    if (!strcmp(cmd, "armor")) {
        if (amount < 1 || amount > 3)
            return snprintf(result, rsz, "error armor_level_must_be_1_to_3");
        if (c->armor >= amount)
            return snprintf(result, rsz, "error already_owned armor_level_%d", c->armor);
        static const int prices[3] = {500, 1500, 3000};
        cost = prices[amount - 1];
    } else if (!strcmp(cmd, "tyres")) {
        if (c->tyres)
            return snprintf(result, rsz, "error already_owned bulletproof_tyres");
        cost = 1000;
    } else if (!strcmp(cmd, "reinforce")) {
        if (c->reinforced)
            return snprintf(result, rsz, "error already_owned reinforced_armor");
        cost = 5000;
    } else {
        return snprintf(result, rsz, "error unknown_command");
    }
    int score = read_player_score();
    if (score < cost)
        return snprintf(result, rsz, "error not_enough_money need_%d have_%d", cost, score);
    write_player_score(score - cost);
    float *hp = (float *)((char *)veh + OFF_CVEHICLE_HEALTH);
    if (!strcmp(cmd, "armor")) {
        c->armor = amount;
        float floor = amount == 1 ? 400.0f : amount == 2 ? 550.0f : 700.0f;
        if (*hp < floor) *hp = floor;
    } else if (!strcmp(cmd, "tyres")) {
        c->tyres = 1;
        if (fn_CAutomobile_FixTyre)
            for (int w = 0; w < 4; w++)
                fn_CAutomobile_FixTyre(veh, w);
    } else {
        c->reinforced = 1;
        if (*hp < 1500.0f) *hp = 1500.0f;
    }
    log_msg("custom car upgrade purchased at mod shop/garage: %s%s cost $%d remaining $%d", kind,
            !strcmp(cmd, "armor") ? (amount == 1 ? "_1" : amount == 2 ? "_2" : "_3") : "",
            cost, score - cost);
    return snprintf(result, rsz, "ok purchased %s%s cost_%d remaining_%d",
                    kind, !strcmp(cmd, "armor") ? (amount == 1 ? "_1" : amount == 2 ? "_2" : "_3") : "",
                    cost, score - cost);
}

// ---- crash guards: car-exit animations in mod-added seats, stale moving-list nodes ----
#define OFF_CENTITY_FLAGS 40
#define OFF_CPHYSICAL_MOVING_NODE 216
#define OFF_CVEHICLE_MODELINFO 1184

static int car_exit_anim_valid(int groupId, int animId)
{
    if (!g_anim_assoc_groups_addr || !g_num_anim_assoc_defs)
        return 1;
    char *groups = *(char **)g_anim_assoc_groups_addr;
    int num_groups = *g_num_anim_assoc_defs;
    if (!groups || num_groups <= 0)
        return 1;
    if (groupId < 0 || groupId >= num_groups)
        return 0;
    char *grp = groups + (size_t)groupId * 0x20;
    char *anim_array = *(char **)(grp + 8);
    int num_anims = *(int *)(grp + 16);
    int id_offset = *(int *)(grp + 20);
    int idx = animId - id_offset;
    if (!anim_array || idx < 0 || idx >= num_anims)
        return 0;
    char *assoc = anim_array + (size_t)idx * 0x20;
    if (!assoc)
        return 0;
    void *hierarchy = *(void **)(assoc + 24);
    return hierarchy != NULL;
}

static int warp_ped_out_of_car(void *veh, void *ped)
{
    if (!veh || !ped)
        return 0;
    if (!ped_in_vehicle(ped))
        return 1;
    if (!fn_SetPedOutCtor || !fn_SetPedOutProcess || !fn_SetPedOutDtor)
        return 0;
    int door = 10;
    if (fn_ComputeTargetDoorToExit)
        door = fn_ComputeTargetDoorToExit(veh, ped);
    unsigned char taskbuf[0x80] __attribute__((aligned(16)));
    memset(taskbuf, 0, sizeof(taskbuf));
    fn_SetPedOutCtor(taskbuf, veh, door, 1);
    if (fn_SetPedOutWarp)
        fn_SetPedOutWarp(taskbuf);
    fn_SetPedOutProcess(taskbuf, ped);
    fn_SetPedOutDtor(taskbuf);
    return !ped_in_vehicle(ped);
}

static bool car_exit_task_hook(void *task, void *ped, int veh_off, int door_off,
                               fn_CTaskSimpleCarExit_ComputeAnimID_t compute,
                               fn_CTaskSimpleCarExit_ProcessPed_t orig)
{
    if (!g_ok || !task || !ped)
        return orig ? (orig(task, ped) != 0) : true;
    void *veh = *(void **)((char *)task + veh_off);
    if (!veh)
        return orig ? (orig(task, ped) != 0) : true;
    if (!vehicle_ptr_alive(veh) || !ped_pool_ptr_valid(ped)) {
        static double last_log = 0.0;
        double now = now_seconds();
        if (now - last_log > 2.0) {
            last_log = now;
            log_msg("car exit guard: invalid vehicle/ped in exit task; finishing task without anim");
        }
        return true;
    }
    void *mi = *(void **)((char *)veh + OFF_CVEHICLE_MODELINFO);
    int groupId = -1, animId = -1;
    if (!mi || !compute) {
        if (orig)
            return orig(task, ped) != 0;
        return true;
    }
    compute(task, &groupId, &animId);
    if (!car_exit_anim_valid(groupId, animId)) {
        void *myveh = *(void **)((char *)ped + OFF_CPED_MYVEHICLE);
        if (myveh && vehicle_ptr_alive(myveh))
            veh = myveh;
        int door = *(int *)((char *)task + door_off);
        (void)door;
        int warped = warp_ped_out_of_car(veh, ped);
        static double last_log = 0.0;
        double now = now_seconds();
        if (now - last_log > 2.0) {
            last_log = now;
            int16_t model = *(int16_t *)((char *)veh + OFF_CENTITY_MODEL);
            log_msg("car exit guard: model %d missing exit anim (group %d anim %d); %s",
                    model, groupId, animId, warped ? "warped ped out safely" : "skipped anim");
        }
        return true;
    }
    return orig ? (orig(task, ped) != 0) : true;
}

static bool hook_CarGetOut_ProcessPed(void *task, void *ped)
{
    return car_exit_task_hook(task, ped, 40, 48, fn_CarGetOut_ComputeAnimID, g_orig_CarGetOut_ProcessPed);
}

static bool hook_CarJumpOut_ProcessPed(void *task, void *ped)
{
    return car_exit_task_hook(task, ped, 32, 44, fn_CarJumpOut_ComputeAnimID, g_orig_CarJumpOut_ProcessPed);
}

static void *install_branch_hook(void *target, void *replacement)
{
#if defined(__aarch64__)
    if (!target || !replacement)
        return NULL;
    void *tramp = mmap(NULL, 4096, PROT_READ | PROT_WRITE | PROT_EXEC,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (tramp == MAP_FAILED)
        return NULL;
    memcpy(tramp, target, 16);
    uint32_t *t = (uint32_t *)((char *)tramp + 16);
    t[0] = 0x58000050u;  // ldr x16, #8
    t[1] = 0xd61f0200u;  // br x16
    uint64_t resume = (uint64_t)((char *)target + 16);
    memcpy(&t[2], &resume, sizeof(resume));

    uint32_t patch[4];
    patch[0] = 0x58000050u;
    patch[1] = 0xd61f0200u;
    uint64_t dest = (uint64_t)replacement;
    memcpy(&patch[2], &dest, sizeof(dest));

    long ps = sysconf(_SC_PAGESIZE);
    if (ps <= 0)
        ps = 4096;
    uintptr_t page = (uintptr_t)target & ~(uintptr_t)(ps - 1);
    if (mprotect((void *)page, (size_t)ps, PROT_READ | PROT_WRITE | PROT_EXEC) != 0)
        return NULL;
    memcpy(target, patch, sizeof(patch));
    __builtin___clear_cache((char *)target, (char *)target + sizeof(patch));
    mprotect((void *)page, (size_t)ps, PROT_READ | PROT_EXEC);
    __builtin___clear_cache((char *)tramp, (char *)tramp + 4096);
    return tramp;
#else
    (void)target;
    (void)replacement;
    return NULL;
#endif
}

static int g_safety_hooks_installed = 0;

static void install_safety_hooks(void)
{
    if (g_safety_hooks_installed || !g_ok)
        return;
    g_safety_hooks_installed = 1;
    if (g_orig_CarGetOut_ProcessPed) {
        void *tramp = install_branch_hook((void *)(g_base + SYM_CTaskSimpleCarGetOut_ProcessPed),
                                          (void *)&hook_CarGetOut_ProcessPed);
        if (tramp)
            g_orig_CarGetOut_ProcessPed = (fn_CTaskSimpleCarExit_ProcessPed_t)tramp;
        else
            log_msg("safety hook: could not hook CTaskSimpleCarGetOut::ProcessPed");
    }
    if (g_orig_CarJumpOut_ProcessPed) {
        void *tramp = install_branch_hook((void *)(g_base + SYM_CTaskSimpleCarJumpOut_ProcessPed),
                                          (void *)&hook_CarJumpOut_ProcessPed);
        if (tramp)
            g_orig_CarJumpOut_ProcessPed = (fn_CTaskSimpleCarExit_ProcessPed_t)tramp;
        else
            log_msg("safety hook: could not hook CTaskSimpleCarJumpOut::ProcessPed");
    }
    log_msg("safety hooks installed: car-exit animation guard + moving-entity list guard");
}

static void clean_stale_moving_entities(void)
{
    if (!g_ok || !g_moving_list_addr || !fn_ListGetHeadPtr || !fn_NodeGetPtr ||
        !fn_NodeGetNextPtr || !fn_NodeRemove || !fn_NodeDelete)
        return;
    void *list = g_moving_list_addr;
    void *node = fn_ListGetHeadPtr(list);
    int removed = 0;
    for (int guard = 0; node && guard < 200000; guard++) {
        void *next = fn_NodeGetNextPtr(node);
        void *ent = fn_NodeGetPtr(node);
        int bad = 0;
        if (!ent) {
            bad = 1;
        } else {
            uintptr_t vptr = *(uintptr_t *)ent;
            if (vptr == 0 || vptr == g_cplaceable_vptr ||
                vptr < g_base || vptr >= g_base + 0x2000000UL) {
                bad = 1;
            } else {
                void *back = *(void **)((char *)ent + OFF_CPHYSICAL_MOVING_NODE);
                if (back != node)
                    bad = 1;
            }
        }
        if (bad) {
            fn_NodeRemove(node, list);
            fn_NodeDelete(node);
            removed++;
        }
        node = next;
    }
    if (removed > 0)
        log_msg("moving-entity list guard: removed %d stale node(s)", removed);
}

static void mod_tick(void)
{
    if (!g_ok)
        return;
    void *ped = fn_FindPlayerPed(0);
    struct LocalState st;
    memset(&st, 0, sizeof(st));
    if (ped) {
        st.ready = 1;
        CVector pos = fn_FindPlayerCoors(0);
        st.x = pos.x;
        st.y = pos.y;
        st.z = pos.z;
        st.h = fn_FindPlayerHeading(0);
        st.hp = *(float *)((char *)ped + OFF_CPED_HEALTH);
        st.ar = *(float *)((char *)ped + OFF_CPED_ARMOUR);
        int slot = (int)*(signed char *)((char *)ped + OFF_CPED_CURRENTWEAPON);
        if (slot < 0 || slot >= 13)
            slot = 0;
        char *wslot = (char *)ped + OFF_CPED_WEAPONSLOTS + slot * SIZE_CWEAPON;
        st.weapon = *(int *)(wslot + OFF_CWEAPON_TYPE);
        st.ammo = *(int *)(wslot + OFF_CWEAPON_AMMOTOTAL);
        void *pdata = fn_CPed_GetPlayerData ? fn_CPed_GetPlayerData(ped) : NULL;
        if (pdata) {
            void *clothes = *(void **)((char *)pdata + OFF_PLAYERDATA_CLOTHES);
            if (clothes)
                memcpy(st.clothes, clothes, SIZE_CLOTHES);
        }
    }

    double now = now_seconds();
    clean_stale_moving_entities();
    if (st.ready) {
        g_last_ready_time = now;
        if (st.z < 800.0f) {
            if (g_outdoor_since == 0.0) g_outdoor_since = now;
        } else {
            g_outdoor_since = 0.0;
        }
    } else {
        g_outdoor_since = 0.0;
    }
    poll_drop_command(&st, now);
    poll_action_command(&st, now);
    process_pending_events(&st);

    int pstate = read_player_state();
    g_player_in_vehicle = (st.ready && fn_FindPlayerVehicle && fn_FindPlayerVehicle(0, false) != NULL) ? 1 : 0;
    if (st.ready) {
        update_banshee_traffic(now);
        patch_all_vehicle_mods();
        update_unlimited_banshee_nitro(now);
        apply_custom_car_upgrades(now);
        update_big_open_spaces(&st, now);
        handle_vehicle_alt_fire(ped);
        {
            void *pveh = fn_FindPlayerVehicle ? fn_FindPlayerVehicle(0, false) : NULL;
            void *drvveh = NULL;
            if (pveh && ped && *(void **)((char *)pveh + OFF_CVEHICLE_PDRIVER) == ped)
                drvveh = pveh;
            int drv_is_aircraft = 0;
            if (drvveh && fn_CVehicle_GetBaseVehicleType) {
                int vt = fn_CVehicle_GetBaseVehicleType(drvveh);
                if (vt == 4 /*HELI*/ || vt == 5 /*PLANE*/ || vt == 9 /*FAKE_PLANE*/)
                    drv_is_aircraft = 1;
            }
            if (drvveh && drvveh != g_prev_driver_vehicle) {
                // Just got into a vehicle: wait for the enter animation/task to finish before
                // warping gang passengers in (boarding mid-enter can crash aircraft/cars).
                g_next_board_check = now + 1.5;
            } else if (drvveh && !drv_is_aircraft && now >= g_next_board_check) {
                auto_board_vehicle(drvveh, &st, 1);
                g_next_board_check = now + 1.5;
            }
            g_prev_driver_vehicle = drvveh;
        }
        if (g_in_game_since == 0.0)
            g_in_game_since = now;
        if (!g_have_profile_save && !g_defaults_applied && now - g_in_game_since >= 2.0) {
            apply_default_loadout(ped);
            g_defaults_applied = 1;
            g_defaults_at = now;
        }
        if (!g_have_profile_save && g_defaults_applied && !g_defaults_reapplied && now - g_defaults_at >= 6.0) {
            apply_default_loadout(ped);
            g_defaults_reapplied = 1;
            g_defaults_at = now;
        }
        if (!g_have_profile_save && g_save_path[0] && g_defaults_applied && g_save_attempts < 5 &&
            now - g_last_save_try >= 12.0 && now - g_in_game_since >= 12.0) {
            g_last_save_try = now;
            g_save_attempts++;
            if (fn_PcSave_SaveSlot) {
                fn_PcSave_SaveSlot(g_pcsave_helper, 0);
                if (access(g_save_path, F_OK) == 0) {
                    g_have_profile_save = 1;
                    log_msg("wrote MP profile save %s", g_save_path);
                }
            }
        }
        if (!g_have_profile_save && g_save_path[0] && access(g_save_path, F_OK) == 0)
            g_have_profile_save = 1;
        if (now - g_last_profile_write >= 2.0 || memcmp(st.clothes, g_last_clothes, SIZE_CLOTHES) != 0) {
            write_profile_json(&st);
            memcpy(g_last_clothes, st.clothes, SIZE_CLOTHES);
            g_last_profile_write = now;
        }

        g_last_player_pos.x = st.x;
        g_last_player_pos.y = st.y;
        g_last_player_pos.z = st.z;
        if (pstate == 0)
            capture_loadout(ped, &g_last_loadout);
        if (g_prev_player_state == 0 && pstate == 1) {
            handle_player_death(&st);
        } else if (g_prev_player_state == 0 && pstate == 2) {
            handle_player_busted(&st);
        } else if (g_prev_player_state != 0 && pstate == 0) {
            handle_player_respawn(ped);
        }
        g_prev_player_state = pstate;

        g_tick_counter++;
        update_gang_array(g_allies, MAX_GANG, ped, &st, now, g_tick_counter);
        update_gang_array(g_enemies, MAX_ENEMIES, ped, &st, now, g_tick_counter);
        auto_world_loot(&st, now, pstate);
        update_heli_pads(&st, now);
        update_tanks(&st, now, pstate);
        update_church_systems(&st, ped, now, pstate);
        process_pending_spawns(&st, now);

        int alive = 0;
        for (int i = 0; i < MAX_GANG; i++) {
            if (g_allies[i].used && g_allies[i].ped && g_allies[i].recruited && !g_allies[i].drops_done && npc_health(g_allies[i].ped) > 0.0f)
                alive++;
        }
        st.gang = alive;
    } else {
        g_in_game_since = 0.0;
        g_prev_player_state = 0;
        g_respawn_action = 0;
        g_last_loadout.valid = 0;
        if (now - g_last_ready_time > 2.0) {
            g_next_loot = g_next_cash = g_next_bridge = g_next_enemy_wave = 0.0;
            g_pending_allies = g_pending_enemies = g_pending_heli = 0;
            g_pending_tank = 0;
            g_next_tank = 0.0;
            g_auto_session_started = 0;
            g_in_church_safe = 0;
            g_next_open_heli = 0.0;
            g_next_family_wave = 0.0;
            g_next_enemy_wave = 0.0;
            g_player_in_vehicle = 0;
            g_prev_driver_vehicle = NULL;
            g_next_board_check = 0.0;
            for (int i = 0; i < 16; i++)
                g_church_spawned[i] = 0;
            destroy_all_npcs();
        }
    }

    pthread_mutex_lock(&g_lock);
    g_local = st;
    struct Peer snap[MAX_PEERS];
    memcpy(snap, g_peers, sizeof(snap));
    pthread_mutex_unlock(&g_lock);

    if (st.ready)
        update_remote_peds(snap, now);
    else
        destroy_all_remote_peds();
}

static void ensure_init(void)
{
    install_crash_handlers();
    if (g_net_started || !g_ok)
        return;
    g_net_started = 1;
    pthread_t th;
    if (pthread_create(&th, NULL, net_thread, NULL) == 0)
        pthread_detach(th);
}

// The port's swap runs on its RenderQueue thread while the game logic/reference
// processing runs on the main thread. Tick the mod from SDL_PollEvent (MessageLoop,
// main thread) so spawning/modifying game entities never races with or re-enters
// the render queue (which previously could hang in vehicle texture creation or
// corrupt CEntity reference lists).
static int (*real_SDL_PollEvent)(void *) = NULL;
static double g_last_poll_tick = 0.0;

extern "C" int SDL_PollEvent(void *event)
{
    if (!real_SDL_PollEvent)
        real_SDL_PollEvent = (int (*)(void *))dlsym(RTLD_NEXT, "SDL_PollEvent");
    if (g_ok) {
        double now = now_seconds();
        if (now - g_last_poll_tick >= 0.008) {
            g_last_poll_tick = now;
            ensure_init();
            mod_tick();
        }
    }
    return real_SDL_PollEvent ? real_SDL_PollEvent(event) : 0;
}

static void (*real_SDL_GL_SwapWindow)(void *) = NULL;

extern "C" void SDL_GL_SwapWindow(void *window)
{
    if (!real_SDL_GL_SwapWindow)
        real_SDL_GL_SwapWindow = (void (*)(void *))dlsym(RTLD_NEXT, "SDL_GL_SwapWindow");
    if (real_SDL_GL_SwapWindow)
        real_SDL_GL_SwapWindow(window);
}

__attribute__((constructor)) static void gtamp_ctor(void)
{
    signal(SIGPIPE, SIG_IGN);
    Dl_info self_info;
    if (dladdr((void *)&gtamp_ctor, &self_info) && self_info.dli_fname) {
        char libpath[512];
        snprintf(libpath, sizeof(libpath), "%s", self_info.dli_fname);
        char *slash = strrchr(libpath, '/');
        if (slash) {
            *slash = 0;                       // .../MP/bin
            slash = strrchr(libpath, '/');
            if (slash) {
                *slash = 0;                   // .../MP
                snprintf(g_crash_log_path, sizeof(g_crash_log_path), "%s/crash.log", libpath);
            }
        }
    }
    const char *env;
    if ((env = getenv("GTAMP_CRASH_LOG")) && *env)
        snprintf(g_crash_log_path, sizeof(g_crash_log_path), "%s", env);
    install_crash_handlers();
    if ((env = getenv("GTAMP_HOST")) && *env)
        snprintf(g_host, sizeof(g_host), "%s", env);
    if ((env = getenv("GTAMP_PORT")) && *env)
        snprintf(g_port, sizeof(g_port), "%s", env);
    const char *rawname = getenv("GTAMP_NAME");
    if (!rawname || !*rawname)
        rawname = getenv("USER");
    sanitize_name(rawname, g_name, sizeof(g_name));
    if ((env = getenv("GTAMP_DISABLE_PEDS")) && *env && strcmp(env, "0"))
        g_peds_enabled = 0;
    if ((env = getenv("GTASA_USER_DIR")) && *env) {
        snprintf(g_user_dir, sizeof(g_user_dir), "%s", env);
    } else {
        const char *home = getenv("HOME");
        snprintf(g_user_dir, sizeof(g_user_dir), "%s/.local/share/gtasa-pc/mp-user", home ? home : ".");
    }
    snprintf(g_profile_path, sizeof(g_profile_path), "%s/mp_profile.json", g_user_dir);
    snprintf(g_save_path, sizeof(g_save_path), "%s/GTASAsf1.b", g_user_dir);
    g_have_profile_save = (access(g_save_path, F_OK) == 0);
    resolve_symbols();
    log_msg("loaded (server %s:%s, name %s, peds=%s, mp profile save=%s)",
            g_host, g_port, g_name, g_peds_enabled ? "on" : "off",
            g_have_profile_save ? "present" : "missing");
}
