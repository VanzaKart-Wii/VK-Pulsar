#ifndef _PUL_NETWORK_EXPANSION_
#define _PUL_NETWORK_EXPANSION_

#include <Network/Network.hpp>
#include <MarioKartWii/RKNet/RKNetController.hpp>
#include <MarioKartWii/RKNet/SELECT.hpp>
#include <MarioKartWii/RKNet/EVENT.hpp>
#include <MarioKartWii/RKNet/ROOM.hpp>
#include <MarioKartWii/RKNet/ITEM.hpp>
#include <MarioKartWii/RKNet/RACEDATA.hpp>
#include <MarioKartWii/RKNet/RH1.hpp>
#include <MarioKartWii/RKNet/RH2.hpp>
#include <MarioKartWii/RKNet/USER.hpp>

/*
Each section has its own way of transmitting the extra data for now:
-SELECT and ROOM use BeforeSend/AfterReception hooks, located at the Export/Import functions of the respective Handlers
-RH1 is done on the fly
*/

namespace Pulsar {
namespace Network {

#pragma pack(push, 1)
struct PulPlayerData { //SELECT struct
    u16 pulCourseVote; //0x0 swapped with rank
    u16 sumPoints; //0x2
    u8 character; //0x4
    u8 kart; //0x5
    u8 prevRaceRank; //0x6 swapped with coursevote
    u8 starRank; //0x8 1st bit of 2nd p is also used to specify customPacket
}; //total size 0x8
size_assert(PulPlayerData, 0x8);


struct PulRH1 : public RKNet::RACEHEADER1Packet {

    //Pulsar data
    u16 pulsarTrackId; //current
    u8 variantIdx;

    //HAW Vote
    u8 chooseNextStatus;
    bool hasTrack;
    u16 nextTrack; //PulsarId

    //KOStats
    u16 timeInDanger;
    u8 almostKOdCounter;
    u8 finalPercentageSum; //to be divided by racecount at the end of the GP

};
struct PulRH2 : public      RKNet::RACEHEADER2Packet {};
struct PulROOM : public     RKNet::ROOMPacket {

    //Generic ROOM settings
    u32 hostSystemContext; //System's context but with just gamemodes taken from the settings
    u8 raceCount;
    u8 blockedTrackCount;  // Number of valid entries in blockedTracks (up to MAX_TRACK_BLOCKING)
    u8 curBlockingArrayIdx;  // Current write index in circular buffer
    bool lastGroupedTrackPlayed;
    u16 blockedTracks[MAX_TRACK_BLOCKING];  // PulsarId array
    
    // Extended Team settings
    //4 bits per row of the team page (ExtendedTeamSelect), the team ID: 24 rows for the 24 players rooms
    //(Race/Players24/Online24.hpp), one per console there
    u8 extendedTeams[12];
};

enum SELECTComboStatus {
    SELECT_COMBO_DISABLED,
    SELECT_COMBO_ENABLED,
    SELECT_COMBO_SELECTING,
    SELECT_COMBO_SELECTED,
    SELECT_COMBO_WAITING_FOR_START,

    SELECT_COMBO_HOST_START,

};

struct PulSELECT : public RKNet::SELECTPacket {

    u16 pulVote; //0x38 no need for 2, they're guaranteed to be the same
    u16 pulWinningTrack; //0x3a
    u8 variantIdx; //0x3c

    /*Sole reason these are here and not in ROOM is for easy additions of these gamemodes to public rooms (regionals) since ROOM does not exist there*/
    //OTT Settings
    u8 allowChangeComboStatus;

    //KOSettings
    u8 koPerRace;
    u8 racesPerKO;
    bool alwaysFinal;

    u8 voteVariantIdx[2];
    u8 prestigeRank[2]; // Rank for each local player
    u8 decimalVR[2]; // Fractional rating digits for extended VR

    //Track blocking
    u8 blockedTrackCount;  // Number of valid entries in blockedTracks
    u8 curBlockingArrayIdx;  // Current write index in circular buffer
    bool lastGroupedTrackPlayed;
    u16 blockedTracks[MAX_TRACK_BLOCKING];  // PulsarId array

    //Ids 12-23 of the host's id table (playerIdToAid has 0-11): sent only in a 24 players room, everywhere else the
    //packet stops before them (PULSELECT_BASE_SIZE) and stays as it was (Race/Players24/Online24Consoles.cpp)
    u8 playerIdToAidExt[12];
    //Red/blue team of aids 12-23 (bit aid - 12 set: red; one player per console there), the rest of the teams being
    //in battleTypeAndTeams. Sent with playerIdToAidExt (Race/Players24/Online24Consoles.cpp, DecideTeams24)
    u16 teamsExt;
};

struct PulRACEDATA : public RKNet::RACEDATAPacket {};
struct PulUSER : public     RKNet::USERPacket {};
struct PulITEM : public     RKNet::ITEMPacket {};
struct PulEVENT : public    RKNet::EVENTPacket {}; //NOT RECOMMENDED as this has variable length
#pragma pack(pop)

static_assert(sizeof(PulROOM) < sizeof(PulSELECT), "ROOM SELECT");
//ROOM and SELECT share their slot of the packet, told apart by the size: SELECT from sizeof(SELECTPacket) on (80661100)
static_assert(sizeof(PulROOM) < sizeof(RKNet::SELECTPacket), "ROOM read as SELECT");
static_assert(sizeof(PulRH1) == 51, "PulRH1 cambiata: aggiorna MatchHeader in mkwSecurity.cpp");
static_assert(sizeof(PulSELECT) == 112, "PulSELECT cambiata: aggiorna RoomSelect in mkwSecurity.cpp");
static const u32 PULSELECT_BASE_SIZE = 98; //what is sent outside a 24 players room

class ExpSELECTHandler {
public:

    static ExpSELECTHandler& Get() { return *reinterpret_cast<ExpSELECTHandler*>(RKNet::SELECTHandler::sInstance); };
    static void DecideTrack(ExpSELECTHandler& self);
    RKNet::OnlineMode  mode; //from page 0x90 OnInit SectionId Switch
    u32 unknown_0x4;
    PulSELECT toSendPacket; //0x8
    PulSELECT* receivedPackets; //sizeof(PulSELECT) + 0x8 = 0x78, this struct is packed (RKNet/RACEDATA.hpp)

    u8 padding[0x80 - (sizeof(PulSELECT) + 0x8 + 4)];
    //Moved from 0x2f0 for 24 aids (Race/Players24/Online24Handlers.inc)
    u64 lastReceivedTimes[24]; //0x80
    u64 unknown_0x350[24]; //0x140
    u32 unknown_0x3b0[24]; //0x200
    u8 padding2[0x2e0 - 0x260];

    u8 lastSentToAid; //0x2e0
    u8 unknown_0x2e4[7];
    u64 lastSentTime; //0x2e8
    u8 vanillaTimes[0x3e0 - 0x2f0]; //0x2f0 moved to 0x70
    u32 hasNewSELECT; //0x3e0 bitflag
    u32 hasNewRACEHEADER_1; //0x3e4 bitflag
    u32 aidsWithAccurateRaceSettings; //0x3e8
    u32 aidsWithAccurateAidPidMap; //0x3ec
    u32 aidsThatHaveVoted; //0x3f0
    u8 unknown_0x3F4[4];
};

u8 GetLastRecvSECTIONSize(u8 aid, u8 sectionIdx);

}//namespace Network
}//namespace Pulsar

#endif