#!/usr/bin/env python3
# Generate gtamp_symbols.h from the game's ELF symbol table (the port binary is not stripped).
# Usage: gen_symbols.py <gta_sa> <output.h>
import subprocess
import sys

SYMBOLS = {
    "FindPlayerPed": "_Z13FindPlayerPedi",
    "FindPlayerCoors": "_Z15FindPlayerCoorsi",
    "FindPlayerHeading": "_Z17FindPlayerHeadingi",
    "CPed_new": "_ZN4CPednwEm",
    "CPed_ctor": "_ZN4CPedC1Ej",
    "CPed_SetModelIndex": "_ZN4CPed13SetModelIndexEj",
    "CPed_Teleport": "_ZN4CPed8TeleportE7CVectorh",
    "CPed_dtor": "_ZN4CPedD1Ev",
    "CPed_delete": "_ZN4CPeddlEPv",
    "CPed_SetPedState": "_ZN4CPed11SetPedStateE9ePedState",
    "CPed_SetCurrentWeapon": "_ZN4CPed16SetCurrentWeaponE11eWeaponType",
    "CPed_SetCharCreatedBy": "_ZN4CPed16SetCharCreatedByEh",
    "CPed_GetPlayerData": "_ZNK4CPed13GetPlayerDataEv",
    "CPlaceable_SetHeading": "_ZN10CPlaceable10SetHeadingEf",
    "CWorld_Add": "_ZN6CWorld3AddEP7CEntity",
    "CWorld_Remove": "_ZN6CWorld6RemoveEP7CEntity",
    "CStreaming_RequestModel": "_ZN10CStreaming12RequestModelEii",
    "CStreaming_LoadAllRequestedModels": "_ZN10CStreaming22LoadAllRequestedModelsEb",
    "CStreaming_HasModelLoaded": "_ZN10CStreaming14HasModelLoadedEi",
    "PcSave_SaveSlot": "_ZN8C_PcSave8SaveSlotEa",
    "PcSaveHelper": "PcSaveHelper",
    "CPed_GiveWeapon": "_ZN4CPed10GiveWeaponE11eWeaponTypejb",
    "CPickups_GenerateNewOne": "_ZN8CPickups14GenerateNewOneE7CVectorjhjjbPc",
    "CPickups_aPickUps": "_ZN8CPickups8aPickUpsE",
    "MI_MONEY": "MI_MONEY",
    "MI_PICKUP_BODYARMOUR": "MI_PICKUP_BODYARMOUR",
    "MI_PICKUP_HEALTH": "MI_PICKUP_HEALTH",
    "CWorld_Players": "_ZN6CWorld7PlayersE",
    "CPlayerInfo_KillPlayer": "_ZN11CPlayerInfo10KillPlayerEv",
    "CPlayerInfo_ArrestPlayer": "_ZN11CPlayerInfo12ArrestPlayerEv",
    "CGameLogic_ForceDeathRestart": "_ZN10CGameLogic17ForceDeathRestartEv",
    "CPools_ms_pVehiclePool": "_ZN6CPools15ms_pVehiclePoolE",
    "CHeli_dtor": "_ZN5CHeliD1Ev",
    "CVehicle_delete": "_ZN8CVehicledlEPv",
    "CWorld_TestSphereAgainstWorld": "_ZN6CWorld22TestSphereAgainstWorldE7CVectorfP7CEntitybbbbbb",
    "CPlayerPed_SetWantedLevel": "_ZN10CPlayerPed14SetWantedLevelEi",
    "CAutomobile_ctor": "_ZN11CAutomobileC1Eihh",
    "CAutomobile_PlaceOnRoadProperly": "_ZN11CAutomobile19PlaceOnRoadProperlyEv",
    "CAutomobile_SetModelIndex": "_ZN11CAutomobile13SetModelIndexEj",
    "ThePaths": "ThePaths",
    "CPathFind_FindNodeClosestToCoors": "_ZN9CPathFind22FindNodeClosestToCoorsE7CVectorhfbbbbb",
    "CPathFind_FindNodePointer": "_ZN9CPathFind15FindNodePointerE12CNodeAddress",
    "CRestart_PoliceRestartPoints": "_ZN8CRestart19PoliceRestartPointsE",
    "CRestart_NumberOfPoliceRestarts": "_ZN8CRestart22NumberOfPoliceRestartsE",
    "CPed_FlagToDestroyWhenNextProcessed": "_ZN4CPed30FlagToDestroyWhenNextProcessedEv",
    "FindPlayerVehicle": "_Z17FindPlayerVehicleib",
    "CPopulation_m_CarGroups": "_ZN11CPopulation11m_CarGroupsE",
    "CPopulation_m_nNumCarsInGroup": "_ZN11CPopulation17m_nNumCarsInGroupE",
    "CPopulation_m_AppropriateLoadedCars": "_ZN11CPopulation23m_AppropriateLoadedCarsE",
    "CModelInfo_GetModelInfo": "_ZN10CModelInfo12GetModelInfoEi",
    "CVehicleModelInfo_SetVehicleFreq": "_ZN17CVehicleModelInfo14SetVehicleFreqEi",
    "CPad_GetPad": "_ZN4CPad6GetPadEi",
    "CPad_GetCarGunFired": "_ZN4CPad14GetCarGunFiredEv",
    "CVehicle_FirePlaneGuns": "_ZN8CVehicle13FirePlaneGunsEv",
    "CVehicle_FireFixedMachineGuns": "_ZN8CVehicle20FireFixedMachineGunsEv",
    "CPools_ms_pPedPool": "_ZN6CPools11ms_pPedPoolE",
    "CTaskSimpleCarSetPedInAsPassenger_ctor": "_ZN33CTaskSimpleCarSetPedInAsPassengerC1EP8CVehicleiP28CTaskUtilityLineUpPedWithCar",
    "CTaskSimpleCarSetPedInAsPassenger_SetWarping": "_ZN33CTaskSimpleCarSetPedInAsPassenger22SetIsWarpingPedIntoCarEv",
    "CTaskSimpleCarSetPedInAsPassenger_ProcessPed": "_ZN33CTaskSimpleCarSetPedInAsPassenger10ProcessPedEP4CPed",
    "CTaskSimpleCarSetPedInAsPassenger_Delete": "_ZN33CTaskSimpleCarSetPedInAsPassengerD0Ev",
    "CTaskSimpleCarGetOut_ProcessPed": "_ZN20CTaskSimpleCarGetOut10ProcessPedEP4CPed",
    "CTaskSimpleCarGetOut_ComputeAnimID": "_ZN20CTaskSimpleCarGetOut13ComputeAnimIDERiS0_",
    "CTaskSimpleCarJumpOut_ProcessPed": "_ZN21CTaskSimpleCarJumpOut10ProcessPedEP4CPed",
    "CTaskSimpleCarJumpOut_ComputeAnimID": "_ZN21CTaskSimpleCarJumpOut13ComputeAnimIDERiS0_",
    "CTaskSimpleCarSetPedOut_ctor": "_ZN23CTaskSimpleCarSetPedOutC1EP8CVehicleib",
    "CTaskSimpleCarSetPedOut_SetWarping": "_ZN23CTaskSimpleCarSetPedOut23SetIsWarpingPedOutOfCarEv",
    "CTaskSimpleCarSetPedOut_ProcessPed": "_ZN23CTaskSimpleCarSetPedOut10ProcessPedEP4CPed",
    "CTaskSimpleCarSetPedOut_dtor": "_ZN23CTaskSimpleCarSetPedOutD1Ev",
    "CCarEnterExit_ComputeTargetDoorToExit": "_ZN13CCarEnterExit23ComputeTargetDoorToExitERK8CVehicleRK4CPed",
    "CAnimManager_ms_aAnimAssocGroups": "_ZN12CAnimManager19ms_aAnimAssocGroupsE",
    "CAnimManager_ms_numAnimAssocDefinitions": "_ZN12CAnimManager26ms_numAnimAssocDefinitionsE",
    "CWorld_ms_listMovingEntityPtrs": "_ZN6CWorld23ms_listMovingEntityPtrsE",
    "CPlaceable_vtable": "_ZTV10CPlaceable",
    "CPtrListDoubleLink_GetHeadPtr": "_ZN18CPtrListDoubleLink10GetHeadPtrEv",
    "CPtrNode_GetPtr": "_ZNK8CPtrNode6GetPtrEv",
    "CPtrNode_GetNextPtr": "_ZN8CPtrNode10GetNextPtrEv",
    "CPtrNodeDoubleLink_Remove": "_ZN18CPtrNodeDoubleLink6RemoveER18CPtrListDoubleLink",
    "CPtrNodeDoubleLink_delete": "_ZN18CPtrNodeDoubleLinkdlEPv",
    "CPlaceable_GetPosition": "_ZN10CPlaceable11GetPositionEv",
    "CWorld_FindGroundZFor3DCoord": "_ZN6CWorld21FindGroundZFor3DCoordEfffPbPP7CEntity",
    "CPickups_GenerateNewOne_WeaponType": "_ZN8CPickups25GenerateNewOne_WeaponTypeE7CVector11eWeaponTypehjbPc",
    "CRestart_FindClosestHospital": "_ZN8CRestart31FindClosestHospitalRestartPointE7CVectorPS0_Pf",
    "CRestart_FindClosestPolice": "_ZN8CRestart29FindClosestPoliceRestartPointE7CVectorPS0_Pf",
    "CPedIntelligence_AddTaskDefault": "_ZN16CPedIntelligence14AddTaskDefaultEP5CTaskb",
    "CPedIntelligence_ClearTasks": "_ZN16CPedIntelligence10ClearTasksEbb",
    "CTask_new": "_ZN5CTasknwEm",
    "CTaskComplexKillPedOnFoot_ctor": "_ZN25CTaskComplexKillPedOnFootC1EP4CPedijjji",
    "CPed_SetPedType": "_ZN4CPed10SetPedTypeEi",
    "CHeli_ctor": "_ZN5CHeliC1Eih",
    "CCivilianPed_ctor": "_ZN12CCivilianPedC1E8ePedTypej",
    "CVehicle_SetVehicleCreatedBy": "_ZN8CVehicle19SetVehicleCreatedByEi",
    "FxManager_FreeUpParticle": "_ZN11FxManager_c14FreeUpParticleEv",
    "CVehicle_new": "_ZN8CVehiclenwEm",
    "CPlaceable_SetOrientation": "_ZN10CPlaceable14SetOrientationEfff",
    "CPlaceable_SetPosition": "_ZN10CPlaceable11SetPositionERK7CVector",
    "CEntity_SetStatus": "_ZN7CEntity9SetStatusEi",
    "CVehicle_SetCarDoorLocks": "_ZN8CVehicle15SetCarDoorLocksE13eCarLockState",
    "CPed_SetPedPositionInCar": "_ZN4CPed19SetPedPositionInCarEv",
    "CVehicle_GetBaseVehicleType": "_ZNK8CVehicle18GetBaseVehicleTypeEv",
    "CVehicleModelInfo_GetHandlingId": "_ZNK17CVehicleModelInfo13GetHandlingIdEv",
    "CVehicleModelInfo_GetVehicleUpgrade": "_ZN17CVehicleModelInfo17GetVehicleUpgradeEi",
    "CVehicleModelInfo_SetVehicleUpgrade": "_ZN17CVehicleModelInfo17SetVehicleUpgradeEii",
    "CModelInfo_IsVehicleModelType": "_ZN10CModelInfo18IsVehicleModelTypeEi",
    "CVehicle_AddVehicleUpgrade": "_ZN8CVehicle17AddVehicleUpgradeEi",
    "CVehicle_GetVehicleUpgradeArray": "_ZN8CVehicle22GetVehicleUpgradeArrayEv",
    "CAutomobile_NitrousControl": "_ZN11CAutomobile14NitrousControlEa",
    "CAutomobile_FixTyre": "_ZN11CAutomobile7FixTyreE7eWheels",
    "cHandlingDataMgr_GetPointer": "_ZN16cHandlingDataMgr10GetPointerEh",
    "mod_HandlingManager": "mod_HandlingManager",
    "MI_NITRO_BOTTLE_SMALL": "MI_NITRO_BOTTLE_SMALL",
    "MI_NITRO_BOTTLE_LARGE": "MI_NITRO_BOTTLE_LARGE",
    "MI_NITRO_BOTTLE_DOUBLE": "MI_NITRO_BOTTLE_DOUBLE",
    "MI_HYDRAULICS": "MI_HYDRAULICS",
    "MI_STEREO_UPGRADE": "MI_STEREO_UPGRADE",
}


def main():
    if len(sys.argv) != 3:
        print("usage: gen_symbols.py <gta_sa> <output.h>", file=sys.stderr)
        return 2
    binary, output = sys.argv[1], sys.argv[2]
    out = subprocess.check_output(["nm", binary], text=True, errors="replace")
    found = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) >= 3 and parts[2] in SYMBOLS.values():
            found[parts[2]] = int(parts[0], 16)
    missing = [k for k, v in SYMBOLS.items() if v not in found]
    if missing:
        print("missing symbols: " + ", ".join(missing), file=sys.stderr)
        return 1
    with open(output, "w") as f:
        f.write("// generated by gen_symbols.py from %s\n" % binary)
        f.write("#pragma once\n")
        for name, mangled in SYMBOLS.items():
            f.write("#define SYM_%s 0x%xULL\n" % (name, found[mangled]))
    print("wrote %s (%d symbols)" % (output, len(SYMBOLS)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
