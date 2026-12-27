#include <kamek.hpp>
#include <MarioKartWii/RKNet/RKNetController.hpp>
#include <MarioKartWii/RKNet/USER.hpp>
#include <MarioKartWii/UI/Section/SectionMgr.hpp>
#include <Race/Players24/Online24.hpp>

namespace Pulsar {
namespace Race {

/*
Online the name tag over a kart takes the colour of the region of the racer's console (CtrlRaceNameBalloon::UpdateInfo,
0=NTSC-J red, 1=NTSC-U blue, 2=PAL green, 3=Australia yellow, 5=Korea magenta, anything else white), which the game
reads from SectionParams' onlineParams.regionId[playerId]. That array has 12 entries and is filled once from the
racers' USER packets: past player 11 (24 player rooms) it read the fields after it, and after the knockouts reshuffle
the players it kept the old order. The region now comes straight from the USER packet of the racer's console, found
through the aid table (Players24::AidOfPlayer, the stock aidsBelongingToPlayerIds outside the 24 player rooms). The
region in the packet is the disc's, or the country's chosen on the Region page (Settings/DisplayRegion.cpp).
*/
static u32 GetNameTagRegion(u32 playerId) {
    const RKNet::Controller* controller = RKNet::Controller::sInstance;
    const RKNet::USERHandler* user = RKNet::USERHandler::sInstance;
    if(controller == nullptr || user == nullptr) {
        const SectionParams* params = SectionMgr::sInstance->sectionParams;
        return playerId < 12 ? params->onlineParams.regionId[playerId] : 0xF;
    }
    const u8 aid = Players24::AidOfPlayer(playerId);
    if(aid >= 24) return 0xF;
    const u8 localAid = controller->subs[controller->currentSub].localAid;
    const RKNet::USERPacket& packet = aid == localAid ? user->toSendPacket : user->receivedPackets[aid];
    return packet.regionId <= 6 ? packet.regionId : 0xF;
}

//Replaces lwz r0, 0x38c(r3) (onlineParams.regionId[playerId]); r30 is the player id, r0 and r3 are free there
asmFunc NameTagRegion() {
    ASM(
        nofralloc;
        stwu r1, -0x10(r1);
        mflr r0;
        stw r0, 0x14(r1);
        mr r3, r30;
        bl GetNameTagRegion;
        lwz r12, 0x14(r1);
        mtlr r12;
        mr r0, r3;
        addi r1, r1, 0x10;
        blr;
    )
}
kmCall(0x807f01fc, NameTagRegion);

}//namespace Race
}//namespace Pulsar
