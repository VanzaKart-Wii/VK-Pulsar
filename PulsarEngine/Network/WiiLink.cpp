/*
    Based on wfc-patcher-wii
    Written by mkwcat

    Copyright (c) 2023-2025 WiiLink
    SPDX-License-Identifier: gpl-2.0-or-later
*/

#include <Network/RSA.hpp>
#include <Network/SHA256.hpp>
#include <Network/WiiLink.hpp>
#include <core/RK/RKSystem.hpp>
#include <core/egg/mem/Heap.hpp>
#include <core/rvl/DWC/DWC.hpp>
#include <core/rvl/DWC/NHTTP.hpp>
#include <core/rvl/ipc/ipc.hpp>
#include <kamek.hpp>

#ifndef _WIILINK_
#define _WIILINK_

/*
The payload runs from this block and patches the game with relative bl instructions, which only
reach +-32 MB: the block has to be in MEM1, next to the game's code. From June to October it came
from the system heap, which sometimes placed it in MEM2 (0x9357xxxx): the login then crashed in the
network thread, jumping from 800d879c (bl qr2_parse_query, patched by the payload) to 0x7F57xxxx,
the MEM2 target cut to 26 bits. The root MEM1 heap has no room left at login, so it is static
again, in Pulsar's own memory (as before June), sized in WiiLink.hpp.
*/
static u8 s_payloadBlock[PAYLOAD_BLOCK_SIZE + 0x20];
static void *s_payload = nullptr;
static bool s_payloadReady = false;
static u8 s_saltHash[SHA256_DIGEST_SIZE];

extern "C" void OSReport(const char *format, ...);
static u32 s_attempts = 0;

/*
    True between handing a request to DWC and its callback firing.

    DWC polls one request handle, kept in s_auth_work, and it can call this hook again
    before the request in that slot has completed. Issuing a second one then overwrites
    the handle and both die: the Dolphin log showed it plainly - two "requesting payload"
    lines 60ms apart, then two -20912 a millisecond apart, far too fast to be the network.
*/
static bool s_requestInFlight = false;

static const u32 MAX_ATTEMPTS = 2;

extern "C" {
void Real_DWCi_Auth_SendRequest(
    int param_1, int param_2, int param_3, int param_4, int param_5, int param_6);

extern s32 *s_auth_work;
extern s32 s_auth_error;
}

static asm void DWCi_Auth_SendRequest(
    int param_1, int param_2, int param_3, int param_4, int param_5, int param_6) {
    // clang-format off
    nofralloc

    stwu r1, -0x1B0(r1)
    b Real_DWCi_Auth_SendRequest
    // clang-format on
}

static bool EnsurePayloadBuffer() {
    if (s_payload != nullptr) return true;

    s_payload = reinterpret_cast<void*>((u32(s_payloadBlock) + 31) & ~31);
    OS::Report("[VK WWFC] payload buffer at %p\n", s_payload);
    return true;
}

bool GenerateRandomSalt(u8 *out) {
    // Generate cryptographic random with ES_Sign
    s32 fd = IOS::Open("/dev/es", IOS::MODE_NONE);
    if (fd < 0) {
        return false;
    }

    u8 dummy[0x20] __attribute((aligned(0x40)));
    dummy[0] = 0x7a;
    u8 eccCert[0x180] __attribute((aligned(0x40)));
    u8 eccSignature[0x3C] __attribute((aligned(0x40)));

    IOS::IOCtlvRequest vec[3] __attribute((aligned(0x40)));
    vec[0].address = &dummy;
    vec[0].size = 1;
    vec[1].address = eccSignature;
    vec[1].size = 0x3C;
    vec[2].address = eccCert;
    vec[2].size = 0x180;

    // ES_Sign
    s32 ret = IOS::IOCtlv(fd, IOS::IOCtlType(0x30), 1, 2, vec);
    IOS::Close(fd);

    if (ret < 0) {
        return false;
    }

    SHA256Context ctx;
    SHA256Init(&ctx);
    SHA256Update(&ctx, eccSignature, 0x3C);
    SHA256Update(&ctx, eccCert, 0x180);
    memcpy(out, SHA256Final(&ctx), SHA256_DIGEST_SIZE);
    return true;
}

s32 HandleResponse(u8 *block) {
    register wwfc_payload *__restrict payload =
        reinterpret_cast<wwfc_payload *>(block);

    if (*reinterpret_cast<u32 *>(payload) != 0x57574643 /* WWFC */) {
        return WL_ERROR_PAYLOAD_STAGE1_HEADER_CHECK;
    }

    if (payload->header.total_size < sizeof(wwfc_payload) ||
        payload->header.total_size > PAYLOAD_BLOCK_SIZE) {
        OS::Report("[VK WWFC] payload size 0x%x does not fit the 0x%x block\n", payload->header.total_size, PAYLOAD_BLOCK_SIZE);
        return WL_ERROR_PAYLOAD_STAGE1_LENGTH_ERROR;
    }
    OS::Report("[VK WWFC] payload size 0x%x of 0x%x\n", payload->header.total_size, PAYLOAD_BLOCK_SIZE);

    if (memcmp(payload->salt, s_saltHash, SHA256_DIGEST_SIZE) != 0) {
        return WL_ERROR_PAYLOAD_STAGE1_SALT_MISMATCH;
    }

    SHA256Context ctx;
    SHA256Init(&ctx);
    SHA256Update(
        &ctx, reinterpret_cast<u8 *>(payload) + sizeof(wwfc_payload_header),
        payload->header.total_size - sizeof(wwfc_payload_header));
    u8 *hash = SHA256Final(&ctx);

    if (!RSAVerify(
            reinterpret_cast<const RSAPublicKey *>(PayloadPublicKey),
            payload->header.signature, hash)) {
        return WL_ERROR_PAYLOAD_STAGE1_SIGNATURE_INVALID;
    }

    // Flush data cache and invalidate instruction cache
    for (register u32 i = 0; i < PAYLOAD_BLOCK_SIZE; i += 0x20) {
        asm(dcbf i, payload; sync; icbi i, payload; isync;);
    }
    s32 (*entryFunction)(wwfc_payload *) =
        reinterpret_cast<s32 (*)(wwfc_payload *)>(
            reinterpret_cast<u8 *>(payload) + payload->info.entry_point);

    return entryFunction(payload);
}

static void FailRequest(s32 error) {
    OSReport("[VK WFC] payload request failed, error=%ld (attempt %lu of %lu)\n",
             (long)error, (unsigned long)(s_attempts + 1), (unsigned long)MAX_ATTEMPTS);

    if (++s_attempts < MAX_ATTEMPTS) {
        s_auth_error = -1;  // one more go
        return;
    }
    s_attempts = 0;
    s_auth_error = error;
}

void OnPayloadReceived(s32 result, void *response, void *userdata) {
    s_requestInFlight = false;

    /*
        On the failure paths the raw NHTTP verdict is worth printing, because our own
        -20912 lumps together causes that are nothing alike. Codes are NHTTP::Error:
        4 DNS, 5 CONNECT, 8 CANCELED - that last one is what a request being pulled out
        from under us looks like, and it cost an evening to recognise.
    */
    if (response == nullptr) {
        OSReport("[VK WFC] no response object (NHTTP result=%ld)\n", (long)result);
        FailRequest(WL_ERROR_PAYLOAD_STAGE1_RESPONSE);
        return;
    }

    NHTTPDestroyResponse(response);

    if (result != 0) {
        OSReport("[VK WFC] NHTTP refused the payload, result=%ld\n", (long)result);
        FailRequest(WL_ERROR_PAYLOAD_STAGE1_RESPONSE);
        return;
    }

    s32 error = HandleResponse(reinterpret_cast<u8 *>(s_payload));
    if (error != 0) {
        FailRequest(error);
        return;
    }

    OSReport("[VK WFC] payload accepted from " WWFC_DOMAIN "\n");

    s_payloadReady = true;
    s_auth_error = -1;  // This error code will retry auth
}

void WiiLinkInit() {
    // Prototipo per aggancio iniziale opzionale
}

static void SendPayloadRequest() {
    if (!EnsurePayloadBuffer()) {
        s_auth_error = WL_ERROR_PAYLOAD_STAGE1_ALLOC;
        return;
    }

    memset(s_payload, 0, PAYLOAD_BLOCK_SIZE);

    u8 salt[SHA256_DIGEST_SIZE];
    if (!GenerateRandomSalt(salt)) {
        s_auth_error = WL_ERROR_PAYLOAD_STAGE1_MAKE_REQUEST;
    }

    static const char *hexConv = "0123456789abcdef";
    char saltHex[SHA256_DIGEST_SIZE * 2 + 1];
    for (int i = 0; i < SHA256_DIGEST_SIZE; i++) {
        saltHex[i * 2] = hexConv[salt[i] >> 4];
        saltHex[i * 2 + 1] = hexConv[salt[i] & 0xf];
    }
    saltHex[SHA256_DIGEST_SIZE * 2] = 0;


    // "Anticheat"
    // Check for the presence of the gecko codehandler, and halt online connections if it is found
    if (*(u32 *)0x80001920 != 0x0) {
        if (*(u32 *)0x80001920 != 0xFEE00090 && *(u32 *)0x80001920 != 0x3C841000) {
            s_auth_error = WL_ERROR_PAYLOAD_STAGE1_WAITING;
            return;
        }
        if (*(u32 *)0x802588F8 != 0x0 || *(u32 *)0x8000629C != 0x4E800020 || *(u32 *)0x80259198 == 0x9421FF98) {
            s_auth_error = WL_ERROR_PAYLOAD_STAGE1_WAITING;
            return;
        }
    }


    char uri[0x100];
    sprintf(uri, "payload?g=RMC%cD00&s=%s", *(char *)0x80000003, saltHex);

    // Generate salt hash
    SHA256Context ctx;
    SHA256Init(&ctx);
    SHA256Update(&ctx, uri, strlen(uri));
    memcpy(s_saltHash, SHA256Final(&ctx), SHA256_DIGEST_SIZE);

    char url[0x100];
    sprintf(
        url, "http://nas." WWFC_DOMAIN "/%s&h=%02x%02x%02x%02x", uri,
        s_saltHash[0], s_saltHash[1], s_saltHash[2], s_saltHash[3]);

    OSReport("[VK WFC] requesting payload from nas." WWFC_DOMAIN "\n");

    void *request = NHTTPCreateRequest(
        url, 0, s_payload, PAYLOAD_BLOCK_SIZE, OnPayloadReceived, 0);

    if (request == nullptr) {
        s_auth_error = WL_ERROR_PAYLOAD_STAGE1_MAKE_REQUEST;
        return;
    }

    s_requestInFlight = true;
    s_auth_work[0x59E0 / 4] = NHTTPSendRequestAsync(request);
}

kmBranchDefCpp(
    0x800ed6e8, 0, void, int param_1, int param_2, int param_3, int param_4,
    int param_5, int param_6) {
    if (s_payloadReady) {
        DWCi_Auth_SendRequest(
            param_1, param_2, param_3, param_4, param_5, param_6);
        return;
    }

    // Something is already in the slot DWC is polling. Leave it alone and let its
    // callback drive what happens next.
    if (s_requestInFlight) return;

    SendPayloadRequest();
}

#endif