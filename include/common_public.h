// SPDX-License-Identifier: MPL-2.0

//! \file common_public.h
//! \brief Defines the structures and and constants that are common to OS and Non-OS specific code.
//! Contains tDevice structure used to send commands to any supported device in the system.
//! \copyright
//! Do NOT modify or remove this copyright and license
//!
//! Copyright (c) 2012-2026 Seagate Technology LLC and/or its Affiliates, All Rights Reserved
//!
//! This software is subject to the terms of the Mozilla Public License, v. 2.0.
//! If a copy of the MPL was not distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

#include "bit_manip.h"
#include "code_attributes.h"
#include "common_types.h"
#include "memory_safety.h"
#include "string_utils.h"
#include "type_conversion.h"

#include <stdarg.h>

#include "version.h"
#if defined(VMK_CROSS_COMP)
#    include "vm_nvme_lib.h"
#endif
#if defined(UEFI_C_SOURCE)
#    include <Protocol/DevicePath.h>      //for device path union/structures
#    include <Protocol/ScsiPassThruExt.h> //for TARGET_MAX_BYTES definition
#endif

#if defined(__FreeBSD__)
// Not including this here even though I thought I might need to because it causes compilation errors all over...not
// really sure why, but this worked...-TJE #include <camlib.h> //for cam structure held in tDevice
#endif

#if defined(_WIN32) && !defined(_NTDDSCSIH_)
#    include <ntddscsi.h>
#endif //_WIN32 & !_NTDDSCSIH_

#include "ciss_helper.h" //because this holds a structure to help with issuing CCISS commands
#include "csmi_helper.h" //because the device structure holds some csmi support structure for when we can issue csmi passthrough commands.

#if defined(__cplusplus)
#    define __STDC_FORMAT_MACROS // NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp)
extern "C"
{
#endif

// This is a bunch of stuff for creating opensea-transport as a dynamic library (DLL in Windows or shared object in
// linux)
#if defined(OPENSEA_TRANSPORT_API)
#    undef OPENSEA_TRANSPORT_API
#endif

#if defined(EXPORT_OPENSEA_TRANSPORT) && defined(STATIC_OPENSEA_TRANSPORT)
#    error "The preprocessor definitions EXPORT_OPENSEA_TRANSPORT and STATIC_OPENSEA_TRANSPORT cannot be combined!"
#elif defined(EXPORT_OPENSEA_TRANSPORT)
#    if defined(_DEBUG) && !defined(OPENSEA_TRANSPORT_COMPILATION_MESSAGE_OUTPUT)
#        pragma message("Compiling opensea-transport as exporting DLL!")
#        define OPENSEA_TRANSPORT_COMPILATION_MESSAGE_OUTPUT
#    endif
#    define OPENSEA_TRANSPORT_API DLL_EXPORT
#elif defined(IMPORT_OPENSEA_TRANSPORT)
#    if defined(_DEBUG) && !defined(OPENSEA_TRANSPORT_COMPILATION_MESSAGE_OUTPUT)
#        pragma message("Compiling opensea-transport as importing DLL!")
#        define OPENSEA_TRANSPORT_COMPILATION_MESSAGE_OUTPUT
#    endif
#    define OPENSEA_TRANSPORT_API DLL_IMPORT
#else
#    if defined(_DEBUG) && !defined(OPENSEA_TRANSPORT_COMPILATION_MESSAGE_OUTPUT)
#        pragma message("Compiling opensea-transport as a static library!")
#        define OPENSEA_TRANSPORT_COMPILATION_MESSAGE_OUTPUT
#    endif
#    define OPENSEA_TRANSPORT_API
#endif

#define OPENSEA_MAX_CONTROLLERS    (8U)
#define MAX_DEVICES_PER_CONTROLLER (256U)
#define MAX_DEVICES_TO_SCAN        (OPENSEA_MAX_CONTROLLERS * MAX_DEVICES_PER_CONTROLLER)
#define MAX_DRIVER_NAME            40
#define MAX_DRIVER_VER_STR         24

#define SERIAL_NUM_LEN             (20) // Going with ATA lengths
#define MODEL_NUM_LEN              (40)
#define FW_REV_LEN                 (8)
#define T10_VENDOR_ID_LEN          (8)
#define DEFAULT_COMMAND_TIMEOUT    (30) // Seconds

    // Forward declare tDevice.
    typedef struct s_tDevice tDevice;

    typedef struct s_apiVersionInfo
    {
        uint8_t majorVersion;
        uint8_t minorVersion;
        uint8_t patchVersion;
        uint8_t reserved;
    } apiVersionInfo;

    // These need to be moved to ata_helper.h
    // NOTE: This structure is defined like this without bitfield ON PURPOSE.
    // DO NOT ADD BITFIELDS
    // DO NOT ADD > 16bit types here in order to keep this packed by compilers correctly.
    // IF this structure is used in another, make sure it begins at a MINIMUM of a 2 byte offset for correct addressing,
    // however 8 byte is recommended! Previously, this was packed and aligned with attributes/pragmas to the compiler,
    // but those were removed after properly fixing this structure so that those extra instructions aren't needed. This
    // prevents potential misaligned addresses on some CPU architectures that require special pointer alignment for data
    // access. This does not affect x86, but does for some like SPARC and possibly ARM.

#define ATA_IDENTIFY_SN_LENGTH (20)
#define ATA_IDENTIFY_MN_LENGTH (40)
#define ATA_IDENTIFY_FW_LENGTH (8)

    typedef struct s_tAtaIdentifyData
    {
        uint16_t Word000;
        uint16_t Word001;
        uint16_t Word002;
        uint16_t Word003;
        uint16_t Word004;
        uint16_t Word005;
        uint16_t Word006;
        uint16_t Word007;
        uint16_t Word008;
        uint16_t Word009;
        union
        {
            M_NONSTRING uint8_t SerNum[ATA_IDENTIFY_SN_LENGTH];
            struct
            {
                uint16_t Word010;
                uint16_t Word011;
                uint16_t Word012;
                uint16_t Word013;
                uint16_t Word014;
                uint16_t Word015;
                uint16_t Word016;
                uint16_t Word017;
                uint16_t Word018;
                uint16_t Word019;
            }; // anonymous to make sure all words are easily accessed. If this creates too many warnings, we can give
               // it the name idSNwords or something-TJE
        }; // anonymous to make access to SN or SN words easier
        uint16_t Word020;
        uint16_t Word021;
        uint16_t Word022;
        union
        {
            M_NONSTRING uint8_t FirmVer[ATA_IDENTIFY_FW_LENGTH]; // 23 24 25 26
            struct
            {
                uint16_t Word023;
                uint16_t Word024;
                uint16_t Word025;
                uint16_t Word026;
            }; // anonymous to make sure all words are easily accessed. If this creates too many warnings, we can give
               // it the name idFWwords or something-TJE
        }; // anonymous to make access to FW or FW words easier
        union
        {
            M_NONSTRING uint8_t ModelNum[ATA_IDENTIFY_MN_LENGTH]; // 27 ... 46
            struct
            {
                uint16_t Word027;
                uint16_t Word028;
                uint16_t Word029;
                uint16_t Word030;
                uint16_t Word031;
                uint16_t Word032;
                uint16_t Word033;
                uint16_t Word034;
                uint16_t Word035;
                uint16_t Word036;
                uint16_t Word037;
                uint16_t Word038;
                uint16_t Word039;
                uint16_t Word040;
                uint16_t Word041;
                uint16_t Word042;
                uint16_t Word043;
                uint16_t Word044;
                uint16_t Word045;
                uint16_t Word046;
            }; // anonymous to make sure all words are easily accessed. If this creates too many warnings, we can give
               // it the name idMNwords or something-TJE
        }; // anonymous to make access to MN or MN words easier
        uint16_t Word047;
        uint16_t Word048;
        uint16_t Word049;

        uint16_t Word050;
        uint16_t Word051;
        uint16_t Word052;
        uint16_t Word053;
        uint16_t Word054;
        uint16_t Word055;
        uint16_t Word056;
        uint16_t Word057; // Total sectors CHS
        uint16_t Word058; // Total sectors CHS
        uint16_t Word059;

        uint16_t Word060; // Total LBAs (28bit)
        uint16_t Word061;
        uint16_t Word062;
        uint16_t Word063;
        uint16_t Word064;
        uint16_t Word065;
        uint16_t Word066;
        uint16_t Word067;
        uint16_t Word068;
        uint16_t Word069;

        uint16_t Word070;
        uint16_t Word071;
        uint16_t Word072;
        uint16_t Word073;
        uint16_t Word074;
        uint16_t Word075;
        uint16_t Word076;
        uint16_t Word077;
        uint16_t Word078;
        uint16_t Word079;

        uint16_t Word080;
        uint16_t Word081;
        uint16_t Word082;
        uint16_t Word083;
        uint16_t Word084;
        uint16_t Word085;
        uint16_t Word086;
        uint16_t Word087;
        uint16_t Word088;
        uint16_t Word089;

        uint16_t Word090;
        uint16_t Word091;
        uint16_t Word092;
        uint16_t Word093;
        uint16_t Word094;
        uint16_t Word095;
        uint16_t Word096;
        uint16_t Word097;
        uint16_t Word098;
        uint16_t Word099;

        uint16_t Word100; // total addressable logical sectors
        uint16_t Word101; // total addressable logical sectors
        uint16_t Word102; // total addressable logical sectors
        uint16_t Word103; // total addressable logical sectors
        uint16_t Word104;
        uint16_t Word105;
        uint16_t Word106;
        uint16_t Word107;
        uint16_t Word108;
        uint16_t Word109;

        uint16_t Word110;
        uint16_t Word111;
        uint16_t Word112;
        uint16_t Word113;
        uint16_t Word114;
        uint16_t Word115;
        uint16_t Word116;
        uint16_t Word117; // sector size
        uint16_t Word118; // sector size
        uint16_t Word119;

        uint16_t Word120;
        uint16_t Word121;
        uint16_t Word122;
        uint16_t Word123;
        uint16_t Word124;
        uint16_t Word125;
        uint16_t Word126;
        uint16_t Word127;
        uint16_t Word128;
        uint16_t Word129;

        uint16_t Word130;
        uint16_t Word131;
        uint16_t Word132;
        uint16_t Word133;
        uint16_t Word134;
        uint16_t Word135;
        uint16_t Word136;
        uint16_t Word137;
        uint16_t Word138;
        uint16_t Word139;

        uint16_t Word140;
        uint16_t Word141;
        uint16_t Word142;
        uint16_t Word143;
        uint16_t Word144;
        uint16_t Word145;
        uint16_t Word146;
        uint16_t Word147;
        uint16_t Word148;
        uint16_t Word149;

        uint16_t Word150;
        uint16_t Word151;
        uint16_t Word152;
        uint16_t Word153;
        uint16_t Word154;
        uint16_t Word155;
        uint16_t Word156;
        uint16_t Word157;
        uint16_t Word158;
        uint16_t Word159;

        uint16_t Word160;
        uint16_t Word161;
        uint16_t Word162;
        uint16_t Word163;
        uint16_t Word164;
        uint16_t Word165;
        uint16_t Word166;
        uint16_t Word167;
        uint16_t Word168;
        uint16_t Word169;

        uint16_t Word170;
        uint16_t Word171;
        uint16_t Word172;
        uint16_t Word173;
        uint16_t Word174;
        uint16_t Word175;
        uint16_t Word176;
        uint16_t Word177;
        uint16_t Word178;
        uint16_t Word179;

        uint16_t Word180;
        uint16_t Word181;
        uint16_t Word182;
        uint16_t Word183;
        uint16_t Word184;
        uint16_t Word185;
        uint16_t Word186;
        uint16_t Word187;
        uint16_t Word188;
        uint16_t Word189;

        uint16_t Word190;
        uint16_t Word191;
        uint16_t Word192;
        uint16_t Word193;
        uint16_t Word194;
        uint16_t Word195;
        uint16_t Word196;
        uint16_t Word197;
        uint16_t Word198;
        uint16_t Word199;

        uint16_t Word200;
        uint16_t Word201;
        uint16_t Word202;
        uint16_t Word203;
        uint16_t Word204;
        uint16_t Word205;
        uint16_t Word206;
        uint16_t Word207;
        uint16_t Word208;
        uint16_t Word209;

        uint16_t Word210;
        uint16_t Word211;
        uint16_t Word212;
        uint16_t Word213;
        uint16_t Word214;
        uint16_t Word215;
        uint16_t Word216;
        uint16_t Word217;
        uint16_t Word218;
        uint16_t Word219;

        uint16_t Word220;
        uint16_t Word221;
        uint16_t Word222;
        uint16_t Word223;
        uint16_t Word224;
        uint16_t Word225;
        uint16_t Word226;
        uint16_t Word227;
        uint16_t Word228;
        uint16_t Word229;

        uint16_t Word230;
        uint16_t Word231;
        uint16_t Word232;
        uint16_t Word233;
        uint16_t Word234;
        uint16_t Word235;
        uint16_t Word236;
        uint16_t Word237;
        uint16_t Word238;
        uint16_t Word239;

        uint16_t Word240;
        uint16_t Word241;
        uint16_t Word242;
        uint16_t Word243;
        uint16_t Word244;
        uint16_t Word245;
        uint16_t Word246;
        uint16_t Word247;
        uint16_t Word248;
        uint16_t Word249;

        uint16_t Word250;
        uint16_t Word251;
        uint16_t Word252;
        uint16_t Word253;
        uint16_t Word254;
        uint16_t Word255;
    } tAtaIdentifyData, *ptAtaIdentifyData;

    M_STATIC_ASSERT(sizeof(tAtaIdentifyData) == 512, ata_identify_must_be_512_bytes);

    // All of the NVME structs in here were moved here to fix a circular include issue
    typedef struct s_nvmeIDPowerState
    {
        uint16_t maxPower; /* centiwatts */
        uint8_t  rsvd2;
        uint8_t  flags;
        uint32_t entryLat; /* microseconds */
        uint32_t exitLat;  /* microseconds */
        uint8_t  readTPut;
        uint8_t  readLat;
        uint8_t  writeLput;
        uint8_t  writeLat;
        uint16_t idlePower;
        uint8_t  idleScale;
        uint8_t  rsvd19;
        uint16_t activePower;
        uint8_t  activeWorkScale;
        uint8_t  rsvd23[9];
    } nvmeIDPowerState;

#define NVME_CTRL_IDENTIFY_SN_LEN (20)
#define NVME_CTRL_IDENTIFY_MN_LEN (40)
#define NVME_CTRL_IDENTIFY_FW_LEN (8)

    typedef struct s_nvmeIDCtrl
    {
        // controller capabilities and features
        uint16_t         vid;
        uint16_t         ssvid;
        M_NONSTRING char sn[NVME_CTRL_IDENTIFY_SN_LEN];
        M_NONSTRING char mn[NVME_CTRL_IDENTIFY_MN_LEN];
        M_NONSTRING char fr[NVME_CTRL_IDENTIFY_FW_LEN];
        uint8_t          rab;
        uint8_t          ieee[3];
        uint8_t          cmic;
        uint8_t          mdts;
        uint16_t         cntlid;
        uint32_t         ver;
        uint32_t         rtd3r;
        uint32_t         rtd3e;
        uint32_t         oaes;
        uint32_t         ctratt;
        uint16_t         rrls;
        uint8_t          reservedBytes110_102[9];
        uint8_t          cntrltype;
        uint8_t          fguid[16]; // 128bit identifier
        uint16_t         crdt1;
        uint16_t         crdt2;
        uint16_t         crdt3;
        uint8_t          reservedBytes239_134[106];
        uint8_t          nvmManagement[16];
        // Admin command set attribues & optional controller capabilities
        uint16_t oacs;
        uint8_t  acl;
        uint8_t  aerl;
        uint8_t  frmw;
        uint8_t  lpa;
        uint8_t  elpe;
        uint8_t  npss;
        uint8_t  avscc;
        uint8_t  apsta;
        uint16_t wctemp;
        uint16_t cctemp;
        uint16_t mtfa;
        uint32_t hmpre;
        uint32_t hmmin;
        uint8_t  tnvmcap[16];
        uint8_t  unvmcap[16];
        uint32_t rpmbs;
        uint16_t edstt;
        uint8_t  dsto;
        uint8_t  fwug;
        uint16_t kas;
        uint16_t hctma;
        uint16_t mntmt;
        uint16_t mxtmt;
        uint32_t sanicap;
        uint32_t hmminds;
        uint16_t hmmaxd;
        uint16_t nsetidmax;
        uint16_t endgidmax;
        uint8_t  anatt;
        uint8_t  anacap;
        uint32_t anagrpmax;
        uint32_t nanagrpid;
        uint32_t pels;
        uint16_t domainIdentifier;
        uint8_t  reservedBytes367_358[10];
        uint8_t  megcap[16];
        uint8_t  reservedBytes511_384[128];
        // NVM command set attributes;
        uint8_t  sqes;
        uint8_t  cqes;
        uint16_t maxcmd;
        uint32_t nn;
        uint16_t oncs;
        uint16_t fuses;
        uint8_t  fna;
        uint8_t  vwc;
        uint16_t awun;
        uint16_t awupf;
        union
        {
            uint8_t nvscc;
            uint8_t icsvscc;
        };
        uint8_t          nwpc;
        uint16_t         acwu;
        uint16_t         optionalCopyFormatsSupported;
        uint32_t         sgls;
        uint32_t         mnan;
        uint8_t          maxdna[16];
        uint32_t         maxcna;
        uint8_t          reservedBytes767_564[204];
        char             subnqn[256];
        uint8_t          reservedBytes1791_1024[768];
        uint8_t          nvmeOverFabrics[256];
        nvmeIDPowerState psd[32];
        uint8_t          vs[1024];
    } nvmeIDCtrl;

    M_STATIC_ASSERT(sizeof(nvmeIDCtrl) == 4096, nvme_ctrl_identify_must_be_4096_bytes);

    M_STATIC_ASSERT(offsetof(nvmeIDCtrl, vs) == 3072, nvme_ctrl_vendor_specific_start_3072);

    //! \enum eNVMeCtrlVSOffsets
    //! \brief Offsets for the nvmeIDCtrl.vs field. Written how the spec offsets are listed.
    //! Idea is to make the offsets in the array easier to access and read when looking at the spec.
    //! \note Offsets are every 8 bytes to keep this from getting too long
    typedef enum eNVMeCtrlVSOffsetsEnum
    {
        VS_OFF_3072 = 0,
        VS_OFF_3080 = 8,
        VS_OFF_3088 = 16,
        VS_OFF_3096 = 24,
        VS_OFF_3104 = 32,
        VS_OFF_3112 = 40,
        VS_OFF_3120 = 48,
        VS_OFF_3128 = 56,
        VS_OFF_3136 = 64,
        VS_OFF_3144 = 72,
        VS_OFF_3152 = 80,
        VS_OFF_3160 = 88,
        VS_OFF_3168 = 96,
        VS_OFF_3176 = 104,
        VS_OFF_3184 = 112,
        VS_OFF_3192 = 120,
        VS_OFF_3200 = 128,
        VS_OFF_3208 = 136,
        VS_OFF_3216 = 144,
        VS_OFF_3224 = 152,
        VS_OFF_3232 = 160,
        VS_OFF_3240 = 168,
        VS_OFF_3248 = 176,
        VS_OFF_3256 = 184,
        VS_OFF_3264 = 192,
        VS_OFF_3272 = 200,
        VS_OFF_3280 = 208,
        VS_OFF_3288 = 216,
        VS_OFF_3296 = 224,
        VS_OFF_3304 = 232,
        VS_OFF_3312 = 240,
        VS_OFF_3320 = 248,
        VS_OFF_3328 = 256,
        VS_OFF_3336 = 264,
        VS_OFF_3344 = 272,
        VS_OFF_3352 = 280,
        VS_OFF_3360 = 288,
        VS_OFF_3368 = 296,
        VS_OFF_3376 = 304,
        VS_OFF_3384 = 312,
        VS_OFF_3392 = 320,
        VS_OFF_3400 = 328,
        VS_OFF_3408 = 336,
        VS_OFF_3416 = 344,
        VS_OFF_3424 = 352,
        VS_OFF_3432 = 360,
        VS_OFF_3440 = 368,
        VS_OFF_3448 = 376,
        VS_OFF_3456 = 384,
        VS_OFF_3464 = 392,
        VS_OFF_3472 = 400,
        VS_OFF_3480 = 408,
        VS_OFF_3488 = 416,
        VS_OFF_3496 = 424,
        VS_OFF_3504 = 432,
        VS_OFF_3512 = 440,
        VS_OFF_3520 = 448,
        VS_OFF_3528 = 456,
        VS_OFF_3536 = 464,
        VS_OFF_3544 = 472,
        VS_OFF_3552 = 480,
        VS_OFF_3560 = 488,
        VS_OFF_3568 = 496,
        VS_OFF_3576 = 504,
        VS_OFF_3584 = 512,
        VS_OFF_3592 = 520,
        VS_OFF_3600 = 528,
        VS_OFF_3608 = 536,
        VS_OFF_3616 = 544,
        VS_OFF_3624 = 552,
        VS_OFF_3632 = 560,
        VS_OFF_3640 = 568,
        VS_OFF_3648 = 576,
        VS_OFF_3656 = 584,
        VS_OFF_3664 = 592,
        VS_OFF_3672 = 600,
        VS_OFF_3680 = 608,
        VS_OFF_3688 = 616,
        VS_OFF_3696 = 624,
        VS_OFF_3704 = 632,
        VS_OFF_3712 = 640,
        VS_OFF_3720 = 648,
        VS_OFF_3728 = 656,
        VS_OFF_3736 = 664,
        VS_OFF_3744 = 672,
        VS_OFF_3752 = 680,
        VS_OFF_3760 = 688,
        VS_OFF_3768 = 696,
        VS_OFF_3776 = 704,
        VS_OFF_3784 = 712,
        VS_OFF_3792 = 720,
        VS_OFF_3800 = 728,
        VS_OFF_3808 = 736,
        VS_OFF_3816 = 744,
        VS_OFF_3824 = 752,
        VS_OFF_3832 = 760,
        VS_OFF_3840 = 768,
        VS_OFF_3848 = 776,
        VS_OFF_3856 = 784,
        VS_OFF_3864 = 792,
        VS_OFF_3872 = 800,
        VS_OFF_3880 = 808,
        VS_OFF_3888 = 816,
        VS_OFF_3896 = 824,
        VS_OFF_3904 = 832,
        VS_OFF_3912 = 840,
        VS_OFF_3920 = 848,
        VS_OFF_3928 = 856,
        VS_OFF_3936 = 864,
        VS_OFF_3944 = 872,
        VS_OFF_3952 = 880,
        VS_OFF_3960 = 888,
        VS_OFF_3968 = 896,
        VS_OFF_3976 = 904,
        VS_OFF_3984 = 912,
        VS_OFF_3992 = 920,
        VS_OFF_4000 = 928,
        VS_OFF_4008 = 936,
        VS_OFF_4016 = 944,
        VS_OFF_4024 = 952,
        VS_OFF_4032 = 960,
        VS_OFF_4040 = 968,
        VS_OFF_4048 = 976,
        VS_OFF_4056 = 984,
        VS_OFF_4064 = 992,
        VS_OFF_4072 = 1000,
        VS_OFF_4080 = 1008,
        VS_OFF_4088 = 1016,
        VS_OFF_4095 = 1023
    } eNVMeCtrlVSOffsets;

    typedef struct s_nvmeLBAF
    {
        uint16_t ms;
        uint8_t  lbaDS;
        uint8_t  rp;
    } nvmeLBAF;

    typedef struct s_nvmeIDNameSpaces
    {
        uint64_t nsze;
        uint64_t ncap;
        uint64_t nuse;
        uint8_t  nsfeat;
        uint8_t  nlbaf;
        uint8_t  flbas;
        uint8_t  mc;
        uint8_t  dpc;
        uint8_t  dps;
        uint8_t  nmic;
        uint8_t  rescap;
        uint8_t  fpi;
        uint8_t  dlfeat;
        uint16_t nawun;
        uint16_t nawupf;
        uint16_t nacwu;
        uint16_t nabsn;
        uint16_t nabo;
        uint16_t nabspf;
        uint16_t noiob;
        uint8_t  nvmcap[16]; // 128bit number
        uint16_t npwg;
        uint16_t npwa;
        uint16_t npdg;
        uint16_t npda;
        uint16_t nows;
        uint16_t mssrl;
        uint16_t mcl;
        uint8_t  msrc;
        uint8_t  rsvd40[11]; // bytes 91:81
        uint32_t anagrpid;
        uint8_t  rsvd1[3]; // bytes 98:96
        uint8_t  nsattr;
        uint16_t nvmsetid;
        uint16_t endgid;
        uint8_t  nguid[16];
        uint8_t  eui64[8];
        nvmeLBAF lbaf[64];
        uint8_t  vs[3712];
    } nvmeIDNameSpaces;

    M_STATIC_ASSERT(sizeof(nvmeIDNameSpaces) == 4096, nvme_namespace_identify_must_be_4096_bytes);

    typedef struct s_nvmeIdentifyData
    {
        nvmeIDCtrl       ctrl;
        nvmeIDNameSpaces ns; // Currently we only support 1 NS - Revisit.
    } nvmeIdentifyData;

    typedef struct s_ataReturnTFRs
    {
        uint8_t error;
        uint8_t secCntExt;
        uint8_t secCnt;
        uint8_t lbaLowExt;
        uint8_t lbaLow;
        uint8_t lbaMidExt;
        uint8_t lbaMid;
        uint8_t lbaHiExt;
        uint8_t lbaHi;
        uint8_t device;
        uint8_t status;
        uint8_t padding[5]; // empty padding to make sure this structure ends on an 8byte aligned boundary
    } ataReturnTFRs;

    static M_INLINE ataReturnTFRs initialize_ATA_RTFRs(void)
    {
        ataReturnTFRs init;
        init.error     = UINT8_C(0);
        init.secCntExt = UINT8_C(0);
        init.secCnt    = UINT8_C(0);
        init.lbaLowExt = UINT8_C(0);
        init.lbaLow    = UINT8_C(0);
        init.lbaMidExt = UINT8_C(0);
        init.lbaMid    = UINT8_C(0);
        init.lbaHiExt  = UINT8_C(0);
        init.lbaHi     = UINT8_C(0);
        init.device    = UINT8_C(0);
        init.status    = UINT8_C(0);
        explicit_zeroes(init.padding, sizeof(init.padding));
        return init;
    }

// Defined by SPC3 as the maximum sense length
#define SPC3_SENSE_LEN   252
#define SPC_INQ_DATA_LEN 96
#define VPD_83H_LEN      64
    typedef struct s_tVpdData
    {
        uint8_t inquiryData[SPC_INQ_DATA_LEN]; // INQ_RETURN_DATA_LENGTH
        uint8_t vpdPage83[VPD_83H_LEN];
    } tVpdData;

    typedef enum eMediaTypeEnum
    {
        MEDIA_HDD       = 0, // rotating media, HDD (ata or scsi)
        MEDIA_SSD       = 1, // SSD (ata or scsi or nvme)
        MEDIA_SSM_FLASH = 2, // Solid state flash module - USB flash drive/thumb drive
        MEDIA_SSHD      = 3, // Hybrid drive.
        MEDIA_OPTICAL   = 4, // CD/DVD/etc drive media
        MEDIA_TAPE      = 5, // Tape Drive media
        MEDIA_NVM       = 6, // All NVM drives
        MEDIA_UNKNOWN        // anything else we find should get this
    } eMediaType;

    typedef enum eDriveTypeEnum
    {
        UNKNOWN_DRIVE,
        ATA_DRIVE,
        SCSI_DRIVE,
        RAID_DRIVE,
        NVME_DRIVE,
        ATAPI_DRIVE,
        FLASH_DRIVE,      // This is a USB thumb drive/flash drive or an SD card, or compact flash, etc
        LEGACY_TAPE_DRIVE // not currently used...
    } eDriveType;

    typedef enum eInterfaceTypeEnum
    {
        UNKNOWN_INTERFACE,
        IDE_INTERFACE,
        SCSI_INTERFACE,
        RAID_INTERFACE,
        NVME_INTERFACE,
        USB_INTERFACE,
        MMC_INTERFACE,
        SD_INTERFACE,
        IEEE_1394_INTERFACE,
    } eInterfaceType;

    // revisit this later as this may not be the best way we want to do this
    typedef struct s_bridgeInfo
    {
        bool     isValid;
        uint16_t childSectorAlignment; // This will usually be set to 0 on newer drives. Older drives may set this
                                       // alignment differently
        uint8_t  padd0[5];
        char     childDriveMN[MODEL_NUM_LEN + 1];
        uint8_t  padd1[7];
        char     childDriveSN[SERIAL_NUM_LEN + 1];
        uint8_t  padd2[3];
        char     childDriveFW[FW_REV_LEN + 1];
        uint8_t  padd3[7];
        uint64_t childWWN;
        char     t10SATvendorID[9]; // VPD page 89h
        uint8_t  padd4[7];
        char     SATproductID[17]; // VPD page 89h
        uint8_t  padd5[7];
        char     SATfwRev[9]; // VPD page 89h
        uint8_t  padd6[7];
        uint32_t childDeviceBlockSize;    // This is the logical block size reported by the drive
        uint32_t childDevicePhyBlockSize; // This is the physical block size reported by the drive.
        uint64_t childDeviceMaxLba;
    } bridgeInfo;

    typedef enum eAdapterInfoTypeEnum
    {
        ADAPTER_INFO_UNKNOWN, // unknown generally means it is not valid or present and was not discovred by low-level
                              // OS code
        ADAPTER_INFO_USB,
        ADAPTER_INFO_PCI,
        ADAPTER_INFO_IEEE1394, // supported under linux today
    } eAdapterInfoType;

    // this structure may or may not be populated with some low-level device adapter info. This will hold USB or
    // PCI/PCIe vendor, product, and revision codes which may help filter capabilities.
    typedef struct s_adapterInfo
    {
        bool             vendorIDValid;
        bool             productIDValid;
        bool             revisionValid;
        bool             specifierIDValid;
        eAdapterInfoType infoType;
        // USB and PCI devices use uint16's for vendor product and revision. IEEE1394 uses uint32's since most of these
        // are 24bit numbers Would an anonymous union for different types be easier??? USB  vs PCI vs IEEE1394???
        uint32_t vendorID;
        uint32_t productID;
        uint32_t revision;
        uint32_t specifierID; // Used on IEEE1394 only
    } adapterInfo;

    typedef struct s_driverInfo
    {
        char driverName[MAX_DRIVER_NAME];
        char driverVersionString[MAX_DRIVER_VER_STR]; // raw, unparsed string in case parsing into below values goes
                                                      // wrong due to variability in how this is reported between linux
                                                      // drivers.-TJE
        bool majorVerValid;
        bool minorVerValid;
        bool revisionVerValid;
        bool buildVerValid;
        uint8_t  reserved[4];
        uint32_t driverMajorVersion;
        uint32_t driverMinorVersion;
        uint32_t driverRevision;
        uint32_t driverBuildNumber; // Likely Windows only
    } driverInfo;

    typedef enum eATASynchronousDMAModeEnum
    {
        ATA_DMA_MODE_NO_DMA,
        ATA_DMA_MODE_DMA,
        ATA_DMA_MODE_MWDMA,
        ATA_DMA_MODE_UDMA
    } eATASynchronousDMAMode;

    typedef enum ePassthroughTypeEnum
    {
        ATA_PASSTHROUGH_SAT = 0, // Should be used unless you know EXACTLY the right pass through to use for a device.
        // All values below are for legacy USB support. They should only be used when you know what you are doing.
        ATA_PASSTHROUGH_CYPRESS,
        ATA_PASSTHROUGH_PROLIFIC,
        ATA_PASSTHROUGH_TI,
        ATA_PASSTHROUGH_NEC,
        ATA_PASSTHROUGH_JMICRON,
        ATA_PASSTHROUGH_JMICRON_PROLIFIC,
        ATA_PASSTHROUGH_SUNPLUS,
        ATA_PASSTHROUGH_PSP, // Some PSP drives use this passthrough and others use SAT...it's not clear if this was
                             // ever even used. If testing for it, test it last.
        ATA_PASSTHROUGH_IO_DATA  = 10,
        ATA_PASSTHROUGH_LOGITEC  = 11,
        ATA_PASSTHROUGH_END_LEGACY_USB =
            ATA_PASSTHROUGH_LOGITEC, // This is set because all legacy USB passthrough's should proceed other
                                 // driver/controller passthroughs on non-USB interfaces.
        ATA_PASSTHROUGH_BEGIN_NON_USB =
            30, // set so if we need to find a passthrough that may be available for drivers or non-USB controllers,
                // they can start at this value.Assuming there will never be 30 different USB passthrough types - TJE
        ATA_PASSTHROUGH_CSMI, // This is a legacy CDB that is implemented in case old CSMI drivers are encountered that
                              // follow the original CSMI spec found online that defines this CDB instead of SAT. It is
                              // not currently tested - TJE
        ATA_PASSTHROUGH_UNKNOWN = 99, // final value to be used by ATA passthrough types
        // NVMe stuff defined here. All NVMe stuff should be 100 or higher with the exception of the default system
        // passthrough
        NVME_PASSTHROUGH_SYSTEM  = 0, // This is for NVMe devices to use the system passthrough. This is the default
                                      // since this is most NVMe devices.
        NVME_PASSTHROUGH_JMICRON = 100,
        NVME_PASSTHROUGH_ASMEDIA = 101,       // ASMedia packet command, which is capable of passing any command
        NVME_PASSTHROUGH_ASMEDIA_BASIC = 102, // ASMedia command that is capable of only select commands. Must be after
                                              // full passthrough that way when trying one passthrough after another it
                                              // can properly find full capabilities before basic capabilities.
        NVME_PASSTHROUGH_REALTEK       = 103,
        NVME_PASSTHROUGH_REALTEK_BASIC = 104,
        NVME_PASSTHROUGH_REALTEK_9220DP = 105, // *** UNIMPLEMENTED *** (profile-table stub, 2026; 0x0BDA dual-port
                                               // NVMe+SAT controller with port mode switch; CDI CDB reference in
                                               // inventory §4.C.1). NVMe-side path pending; SAT side already covered
                                               // by the ATA_PASSTHROUGH_SAT + Realtek quirk flags today.
        // Add other vendor unique SCSI to NVMe passthrough here
        NVME_PASSTHROUGH_UNKNOWN,
        // No passthrough
        PASSTHROUGH_NONE = INT32_MAX
    } ePassthroughType;

    typedef struct s_ataOptions
    {
        eATASynchronousDMAMode dmaMode;
        bool                   dmaSupported;
        bool                   readLogWriteLogDMASupported;
        bool                   readBufferDMASupported;
        bool                   writeBufferDMASupported;
        bool                   downloadMicrocodeDMASupported;
        bool                   taggedCommandQueuingSupported;
        bool                   nativeCommandQueuingSupported;
        bool                   readWriteMultipleSupported;
        uint8_t                logicalSectorsPerDRQDataBlock;
        bool                   isParallelTransport;
        bool isDevice1;   // Don't rely on this. Only here for some OS's/passthroughs. Most shouldn't need this. SAT or
                          // the OS's passthrough will ignore this bit in the commands anyways.
        bool chsModeOnly; // AKA LBA not supported. Only really REALLY old drives should set this.
        bool writeUncorrectableExtSupported;
        bool fourtyEightBitAddressFeatureSetSupported;
        bool generalPurposeLoggingSupported;
        bool
            alwaysCheckConditionAvailableBit; // this will cause all commands to set the check condition bit. This means
                                              // any ATA Passthrough command should always get back an ATA status which
                                              // may help with sense data and judging what went wrong better. Be aware
                                              // that this may not be liked on some devices and some may just ignore it.
        bool enableLegacyPassthroughDetectionThroughTrialAndError; // This must be set to true in order to work on
                                                                   // legacy (ancient) passthrough if the VID/PID is not
                                                                   // in the list and not read from the system.
        bool senseDataReportingEnabled; // this is to track when the RTFRs may contain a sense data bit so it can be
                                        // read automatically.
        uint8_t forceSATCDBLength; // set this to 12, 16, or 32 to force a specific CDB length to use. If you set 12,
                                   // but send an extended command 16B will be used if any extended registers are set.
                                   // Same with 32B will be used if ICC or AUX are set.
        bool sataReadLogDMASameAsPIO; // not all SATA drives allow reading SATA specific pages with the DMA command.
                                      // This specifies that it is allowed. (NCQ error log, phy event counters log, etc)
        bool noNeedLegacyDeviceHeadCompatBits; // original ATA spec required bits 7 and 5 to be set to 1. This was
                                               // removed a long time ago, but can affect just about any pata device.
                                               // This helps change when to set them as they are not needed on SATA (or
                                               // shouldn't be)
        bool dcoDMASupported;                  // DCO identify and DCO set DMA commands are supported.
        bool hpaSecurityExtDMASupported;       // HPA security extension DMA commands are supported.
        bool sanitizeOverwriteDefinitiveEndingPattern;
        bool nopSupported;   // NOP supported bit in identify is set.
        uint8_t reserved[3]; // reserved padding to keep 8 byte aligned structure for any necessary flags in the future.
    } ataOptions;

    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_tDevice_ATA_DMA_Mode(tDevice* M_NONNULL device, eATASynchronousDMAMode mode);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API M_PURE_FUNC eATASynchronousDMAMode get_tDevice_ATA_DMA_Mode(const tDevice* M_NONNULL device)
        M_REPRODUCIBLE;

    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void disable_tDevice_ATA_DMA(
        tDevice* M_NONNULL device); // restore is only possible with fill_drive_info call

    typedef enum eZonedDeviceTypeEnum
    {
        ZONED_TYPE_NOT_ZONED      = 0,
        ZONED_TYPE_HOST_AWARE     = 1,
        ZONED_TYPE_DEVICE_MANAGED = 2,
        ZONED_TYPE_RESERVED       = 3,
        ZONED_TYPE_HOST_MANAGED   = 4
    } eZonedDeviceType;

    // This is used by the software SAT translation layer. DO NOT Update this directly
    typedef struct s_softwareSATFlags
    {
        bool identifyDeviceDataLogSupported; // TODO: each supported subpage of this log
        bool deviceStatisticsSupported; // if set to true, any 1 of the bools in the following struct is set to true
                                        // (supported)
        struct
        {
            bool rotatingMediaStatisticsPageSupported;
            bool generalErrorStatisticsSupported;
            bool temperatureStatisticsSupported;
            bool solidStateDeviceStatisticsSupported;
            bool generalStatisitcsSupported;
            bool dateAndTimeTimestampSupported; // on general statistics page
        } deviceStatsPages;
        bool currentInternalStatusLogSupported; // Needed for Error history mode of the read buffer command
        bool savedInternalStatusLogSupported;   // Needed for Error history mode of the read buffer command
        bool deferredDownloadSupported;         // Read from the identify device data log
        bool hostLogsSupported;                 // log addresses 80h - 9Fh
        bool senseDataDescriptorFormat; // DO NOT SET DIRECTLY! This should be changed through a mode select command to
                                        // the software SAT layer. false = fixed format, true = descriptor format
        bool dataSetManagementXLSupported; // Needed to help the translator know when this command is supported so it
                                           // can be used.
        bool zeroExtSupported;
        uint8_t       rtfrIndex;
        ataReturnTFRs ataPassthroughResults[16];
        // Other flags that would simplify the software SAT code:
        //  it may be possible to combine software SAT and drive_info flags to simplify this all-TJE
        // SMART supported/enabled
        // SMART self test support
        // long self test time
        // SMART error logging
        // TRIM support (rzat, drat) + sectors per trim
        // dataset management xl support
        // write uncorrectable ext support
        // EPC supported/enabled
        // Legacy standby timer matches values in standard (versus being vendor specific)
        // APM supported/enabled and current value. Store initial value of APM when software SAT translator was started
        // for default page as well. save initial read-look ahead and write cache settings when SAT translator was
        // started for default values separate supported/enabled flags for these features as well. maxLBA logical block
        // size physical block size exponenet GPL supported detected pata vs SATA drive current transfer mode and
        // supported modes (UDMA, MWDMA, PIO, etc) store last value of legacy standby timer media SN WWN MN? SN?
        // download microcode support (dma, modes, etc)
        // Sanitize modes supported
    } softwareSATFlags;

    typedef enum eSATFixedFormatSenseHack
    {
        SAT_FIXED_SENSE_HACK_NONE = 0, // no hack, use sense data as is as this response is compliant
        SAT_FIXED_SENSE_HACK_ONLY_ASC_ASCQ_ATA_INFO_ALLOWED, // only trust sense when ASC and ASCQ is set to ATA
                                                             // response information
        SAT_FIXED_SENSE_HACK_ANY_SENSE_ALLOWED,   // Trust that translation of error fields is valid for any sense codes
                                                  // as SAT allows since testing shows that even other sense codes still
                                                  // put the registers where SAT specifies
        SAT_FIXED_SENSE_HACK_UNALIGNED_WRITE_BUG, // libata / SATL quirk for ASC/ASCQ 21/04 ("Unaligned Write
                                                  // Command"). Some translators return a fixed-format sense block
                                                  // where ATA task-file bytes are only partially recoverable and may
                                                  // be placed in non-standard locations. This mode means the caller
                                                  // may recover whatever fields can be validated by NOP discovery,
                                                  // must treat unrecovered fields as zero, and should prefer
                                                  // WARN_INCOMPLETE_* when the response is only partially reliable.
        SAT_FIXED_SENSE_HACK_FIXED_FORMAT_SWAPPED_LBA_BYTE_ORDER, // Some SATLs (e.g., PMCS) return LBA bytes in Command
                                                                  // Specific Information with swapped byte order
    } eSATFixedFormatSenseHack;

    typedef enum eNonDataTest
    {
        // add possible cases here for other issues we detect.
        ATA_NON_DATA_TEST_LBA_ZERO_AND_COUNT_ZERO = -3,
        ATA_NON_DATA_TEST_LBA_ZERO_ONLY           = -2,
        ATA_NON_DATA_TEST_COUNT_ZERO_ONLY         = -1,
        ATA_NON_DATA_TEST_NONE                    = 0, // not tested yet
        ATA_NON_DATA_TEST_INDETERMINATE, // Tested, but received inconclusive results, so allow things as "normal"
        // Add possible cases here
        ATA_NON_DATA_TEST_ALLOW_ALL = 0xFF // Setting a max here.
    } eNonDataTest;

    // DMA protocol selection for ATA passthrough (replaces the alwaysUseDMAInsteadOfUDMA bool).
    // AUTO = 0 keeps the current default path: assume MWDMA/UDMA from identify and let the
    // existing fallback logic work. Fixed values refine that behavior for known adapters.
    typedef enum eATA_DMA_Selection
    {
        ATA_DMA_SEL_AUTO     = 0, // not tested/inferred yet so use the normal discovery path
        ATA_DMA_SEL_USE_DMA,      // force DMA (MWDMA/SWDMA) mode; the translator does not like UDMA
        ATA_DMA_SEL_USE_UDMA,     // UDMA only; the current default behavior made explicit
        ATA_DMA_SEL_USE_EITHER,   // either protocol acceptable (try UDMA, DMA fallback is fine)
        ATA_DMA_SEL_NO_DMA        // no DMA passthrough of any kind; PIO only (pairs with the dmaNotSupported / NDMA hack)
    } eATA_DMA_Selection;

    // Sync cache command mode (replaces the syncCacheCmdSize int8_t: 0=unset, <0=not supported, 10, 16).
    typedef enum eSCSI_Sync_Cache_Mode
    {
        SYNC_CACHE_AUTO  = 0, // use the normal path: determine from the current command capability checks
        SYNC_CACHE_10B,      // use the 10B SYNCHRONIZE CACHE command only
        SYNC_CACHE_16B,      // use the 16B SYNCHRONIZE CACHE command only
        SYNC_CACHE_NONE      // not supported; do not issue SYNCHRONIZE CACHE at all
    } eSCSI_Sync_Cache_Mode;

    // Legacy passthrough retry selection. RETRY_NONE = 0 is the library default (no retry).
    // When a profile sets one of the legacy values, the initial identify retry ladder re-issues
    // identify with that legacy USB passthrough if the SAT identify failed with an
    // invalid-operation-code sense; any further legacy types can be added to this enum.
    typedef enum eRetryPTType
    {
        RETRY_NONE  = 0, // do not retry with a different passthrough type at all
        RETRY_JMICRON,   // retry with the ATA_PASSTHROUGH_JMICRON legacy CDB
        RETRY_IODATA,    // retry with the ATA_PASSTHROUGH_IO_DATA legacy CDB
        RETRY_NEC        // retry with the ATA_PASSTHROUGH_NEC legacy CDB
                         // further legacy types can be added here as needed
    } eRetryPTType;

    // Report LUNS mode. AUTO = 0 keeps the current condition exactly (allowed only for
    // direct-attached SCSI > SCSI2; force-skipped on USB/1394). WORKS issues the command even
    // on USB/1394 when the adapter is known to tolerate it; BROKEN skips it everywhere.
    typedef enum eSCSI_Report_Luns_Mode
    {
        REPORT_LUNS_AUTO   = 0, // keep the current condition and skip behavior
        REPORT_LUNS_BROKEN,     // do not issue REPORT LUNS at all, even on direct-attach SCSI
        REPORT_LUNS_WORKS       // issue it even through USB/1394 bridges
    } eSCSI_Report_Luns_Mode;

    // READ CAPACITY command-size mode for known-broken/16B-required adapters. Stamped from the adapter
    // profile table for the kernel US_FL_NEEDS_CAP16 class (e.g. 0x174C:55AA AS2105 - inferred from the
    // kernel workaround, PH_DATA_UNVERIFIED until retest). AUTO = 0 keeps the current path.
    typedef enum eSCSI_Read_Capacity_Mode
    {
        READ_CAPACITY_AUTO           = 0, // use whatever the current command-capability checks select
        READ_CAPACITY_TEN_B_ONLY,         // only the 10-byte READ CAPACITY is trustworthy
        READ_CAPACITY_SIXTEEN_B_ONLY      // only the 16-byte READ CAPACITY (10B response is bogus)
    } eSCSI_Read_Capacity_Mode;

    // FUA (Force Unit Access) handling mode. Stamped from the adapter profile table for the kernel
    // US_FL_BROKEN_FUA class (e.g. JMicron JMS56x 0x152D:0567/2329 - inferred from the kernel workaround,
    // PH_DATA_UNVERIFIED until retest). AUTO = 0 keeps the current path.
    typedef enum eSCSI_FUA_Mode
    {
        FUA_MODE_AUTO                 = 0, // issue FUA-bearing commands on the normal path
        FUA_MODE_NOT_SUPPORTED,           // the bridge drops/ignores FUA: issue without the bit
        FUA_MODE_BROKEN_EMULATE_FLUSH    // FUA corrupts the transfer: strip the bit and issue an explicit
                                         // SYNCHRONIZE CACHE afterwards when a flush is actually wanted
    } eSCSI_FUA_Mode;

    // Where the task-file registers (RTFRs) appear in fixed-format sense data, based on the SAT
    // revision/implementation. TEST_WITH_NOP = 0 keeps the current behavior: run the NOP
    // discovery sequence on open. The fixed values let known devices/hardware skip that test
    // sequence on open. Orthogonal to eSATFixedFormatSenseHack (which holds the discovered
    // RESULT of the test).
    // Scope of the mismatch in the real world: it only has consequences for ATA drives under ~2TB
    // (28-bit LBA) behind a SATL (USB bridges, SAS adapters, etc.) - on 48-bit LBA drives the
    // 28-bit LBA task-file registers the workaround paths depend on go unused (all zeros), so the
    // difference between the layouts is behaviorally moot. Known SATL families:
    //   SAT-3 compliant (SAT-3 layout): none stampable from current data. HPE/PMC-Sierra SATLs
    //   LOOK compliant on 48-bit LBA drives (10TB STM: 6/6 NOP match, nopResults.txt) but byte-swap
    //   the LBA task-file registers on 28-bit LBA drives (1TB STM), so they stay probe-driven.
    //   SAT-2/era layout: all SATL adapters in the USB profile table (stamped FF_FMT_SAT2_FIXED_FORMAT
    //   at the set_USB_Passthrough_Hacks_By_PID_and_VID choke point) and LSI/Avago/Broadcom HBAs
    //   (stamped in set_SAT_Flags_From_ATA_Info from the reported SAT vendor).
    //   Probe-required: linux/libata (kernel-version-dependent unaligned-write behavior) and PMCS
    //   (drive-dependent, above).
    typedef enum eSAT_Fixed_Sense_Format
    {
        FF_FMT_TEST_WITH_NOP         = 0, // run the NOP RTFR-location test on open (current behavior)
        FF_FMT_SAT2_FIXED_FORMAT,        // SAT-2/era fixed-format layout (e.g. libata/ACS style)
        FF_FMT_SAT3_LATER_FIXED_FORMAT  // SAT-3 and later standard fixed-format layout
    } eSAT_Fixed_Sense_Format;

// This is for test unit ready after failures to keep up performance on devices that slow down a LOT durring error
// processing (USB mostly)
#define TURF_LIMIT        10
#define MAX_VPD_ATTEMPTS  5
#define MAX_LP_ATTEMPTS   5
#define MAX_MP6_ATTEMPTS  8
#define MAX_MP10_ATTEMPTS 8
    // The passthroughHacks structure is to hold information to help with passthrough on OSs, USB adapters, SCSI
    // adapters, etc. Most of this is related to USB adapters though.
    // Provenance for how a passthrough hack was determined. Flag enumeration (each value a unique flag) so the
    // sources that set the tDevice passThroughHacks accumulate, OR'd into the hackSources bit-flag word (see the
    // s_passthroughHacks structure below); the tDevice zero-init at discovery clears the word, so a stamp latches
    // for the session. Identity-class sources (known from identity) and discovery-class sources (OS discovery,
    // probes, runtime state) are checked with the PH_REPORTED_ID_MASK / PH_OS_DISCOVERY_MASK predicates below so
    // the transfer-size and probe-suppression guards can tell "known from identity" from "guessed.".
    typedef enum M_FLAG_ENUM ePassthroughHackSource
    {
        PH_NONE               = 0u,     // no flag: the cleared state after the tDevice zero-init; the identity value for comparisons against hackSources
        PH_BY_ADAPTER_ID      = 1u << 0, // host adapter identity: (vid,pid / ssvid:ssdid) table lookup (USB, PCIe, FireWire) -- high-confidence, vendor-assigned
        PH_BY_DEVICE_REPORTED = 1u << 1, // device self-report: SCSI inquiry strings, SAT VPD data, ATA identify
        PH_BY_OS_DISCOVERY    = 1u << 2, // known from OS-level or RAID-library discovery paths
        PH_BY_PROBE           = 1u << 3, // learned by trial-and-error commands issued to the device (probe confirmed)
        PH_BY_HEURISTIC       = 1u << 4, // inferred from observed device behavior (signature/fallback discovery)
        PH_RUNTIME_STATE      = 1u << 5, // transient session bookkeeping (counters, one-shot state)
        // Data-quality marker (not a source class): OR'd in with PH_BY_ADAPTER_ID when an adapter-profile row's
        // values are inferred (doc/kernel/tools) rather than field-tested. Deliberately excluded from both
        // provenance masks above so transfer-size/probe-suppression guards are not affected. Cleared for a
        // field at retest when a probe re-stamps it with PH_BY_PROBE.
        PH_DATA_UNVERIFIED    = 1u << 6,
        // Not an identity source. Used only by the USB lookup-miss safety net (adapter_Apply_USB_Defaults):
        // the interface class is known (USB) but the adapter's identity is not, so these defaults must not
        // trip the identity-class provenance gate (inquiry-based identification, probe suppression,
        // transfer-size start). Deliberately excluded from both provenance masks below.
        PH_BY_ADAPTER_DEFAULT = 1u << 7
    } ePassthroughHackSource;

    typedef struct s_passthroughHacks
    {
        // generic information up top.
        // Provenance: which source set any of the passthrough hacks below. Latching OR-accumulation of
        // ePassthroughHackSource flags, cleared only by the tDevice zero-init at discovery. Checked with the
        // PH_REPORTED_ID_MASK / PH_OS_DISCOVERY_MASK predicates further below.
        ePassthroughHackSource hackSources;
        ePassthroughType passthroughType; // This should be left alone unless you know for a fact which passthrough to
                                          // use. SAT is the default and should be used unless you know you need a
                                          // legacy (pre-SAT) passthrough type.
        bool testUnitReadyAfterAnyCommandFailure; // This should be done whenever we have a device that is known to
                                                  // increase time to return response to bad commands. Many USB bridges
                                                  // need this.
        uint8_t
            turfValue; // This holds the number of times longer it takes a device to respond without test unit ready.
                       // This is held here to make it easier to change library wide without retesting a device.
        // SCSI hacks are those that relate to things to handle when issuing SCSI commands that may be translated
        // improperly in some cases.
        struct
        {
            /*This comment breaks down each ATA passthrough hack based on the output short-names from
            openSeaChest_PassthroughTest UNA - unitSNAvailable RW6 - readWrite.rw6 RW10 - readWrite.rw10 RW12 -
            readWrite.rw12 RW16 - readWrite.rw16 NVPD - noVPDPages NMP - noModePages NLP - noLogPages NLPS -
            noLogSubPages MP6 - mode6bytes NMSP - noModeSubPages NRSUPOP - noReportSupportedOperations SUPSOP -
            reportSingleOpCodes REPALLOP - reportAllOpCodes SECPROT - securityProtocolSupported SECPROTI512 -
            securityProtocolWithInc512 PRESCSI2 - preSCSI2InqData (uncommon and the fields to specify offsets and
            lengths must be handled manually as the software cannot report this by itself)
            //NORWZ/NZTL - not currently handled. No zero length on read or write commands since adapter doesn't handle
            these properly. MXFER - maxTransferLength (bytes) WBND - write buffer no deferred download. PMC specific
            workaround at this time.-TJE MP6FORSPZ - use mode sense/select 6 for pages with subpage 0. Some USB adapters
            will support a page only with mode sense/select 6 but will not support the same page with the 10 byte
            command.
            TODO: More hacks for strange adapters as needed can be added in here.
            */
            bool unitSNAvailable; // This means we can request this page even if other VPD pages don't work.
            struct
            {
                bool available; // means that the bools below have been set. If not, need to use default read/write
                                // settings in the library.
                bool rw6;
                bool rw10;
                bool rw12;
                bool rw16;
            } readWrite;
            bool noVPDPages;  // no VPD pages are supported. The ONLY excetion to this is the unitSNAvailable bit above.
                              // Numerous USBs tested will only support that page...not even the list of pages will be
                              // supported by them.
            bool noModePages; // no mode pages are supported
            bool noLogPages;  // no mode pages are supported
            bool noLogSubPages;
            bool mode6bytes;                  // mode sense/select 6 byte commands only
            bool noModeSubPages;              // Subpages are not supported, don't try sending these commands
            bool noReportSupportedOperations; // report supported operation codes command is not supported.
            bool reportSingleOpCodes; // reporting supported operation codes specifying a specific operation code is
                                      // supported by the device.
            bool reportAllOpCodes;    // reporting all operation codes is supported by the device.
            bool securityProtocolSupported;  // SCSI security protocol commands are supported
            bool securityProtocolWithInc512; // SCSI security protocol commands are ONLY supported with the INC512 bit
                                             // set.
            bool preSCSI2InqData; // If this is true, then the struct below is intended to specify where, and how long,
                                  // the fields are for product ID, vendorID, revision, etc. This structure will likely
                                  // need multiple changes as these old devices are encountered and work is done to
                                  // support them - TJE
            struct
            {
                uint8_t productIDOffset; // If 0, not valid or reported
                uint8_t productIDLength; // If 0, not valid or reported
                uint8_t productRevOffset;
                uint8_t productRevLength;
                uint8_t vendorIDOffset;
                uint8_t vendorIDLength;
                uint8_t serialNumberOffset;
                uint8_t serialNumberLength;
            } scsiInq;
            bool writeBufferNoDeferredDownload; // Write buffer is filtered and does not allow updating firmware using
                                                // deferred download. Specific to PMC 8070 for now
            uint8_t mp6sp0Success; // this is for the next option so that it can be set when detected automatically-TJE
            bool    useMode6BForSubpageZero; // mode pages with subpage zero are supported, but only using 6 byte mode
                                             // commands for some unknown reason.
            uint8_t attemptedMP6s;
            uint8_t successfulMP6s; // counter for number of times mode page 6 read correctly. Can be used for automatic
                                    // setting of hacks.
            uint8_t attemptedMP10s;
            uint8_t successfulMP10s; // counter for number of times mode page 10 read correctly. Can be used for
                                     // automatic setting of hacks.
            uint8_t attemptedLPs;
            uint8_t successfulLPs; // counter for number of times a log page read correctly. Can be used for automatic
                                   // setting of hacks.
            uint8_t attemptedVPDs;
            uint8_t successfulVPDs; // counter for number of times a VPD page read correctly. Can be used for automatic
                                    // setting of hacks.
            bool    cmdDTchecked; // SPC cmdDT to check for commands supported. Old and replaced by report supported op
                                  // codes. This is here so it can be checked in a function and stored while running
            bool    cmdDTSupported; // If above bool is true, then this holds if cmdDT is supported and can be used to
                                    // check if commands are supported or not. Really only for old drives -TJE
            bool    noCompareLogicalBlocks; // when set, the verify with bytecheck = 1 is not supported
            uint32_t maxTransferLength;     // Maximum SCSI command transfer length in bytes. Mostly here for USB where
                                            // translations aren't accurate or don't show this properly.
            int8_t   readBufferCmdSize;     // 0 = not set, <0 = not supported, 10 = 10B, 16 = 16B
            bool noSATVPDPage; // when this is set, the SAT VPD is not available and should not be read, skipping ahead
                               // to instead directly trying a passthrough command
            eSCSI_Sync_Cache_Mode syncCacheMode; // AUTO = normal path, 10B/16B fixed, or NONE (never issue SYNC CACHE)
            eSCSI_Report_Luns_Mode reportLunsMode; // how to deal with REPORT LUNS (AUTO = current USB/1394-skip behavior)
            eSCSI_Read_Capacity_Mode readCapacityMode; // command-size quirk for READ CAPACITY (AUTO = normal path)
            eSCSI_FUA_Mode fuaMode;                    // FUA handling quirk (AUTO = normal path)
            bool readCapacityOffByOne;   // READ CAPACITY LBA count is off by one; compensate (reserved; FreeBSD UQ class)
            bool rbcCapacityPadTo12;     // RBC capacity values must be padded to 12 bytes (reserved; FreeBSD UQ class)
            int8_t writeAndVerifyCmdSize; // 0 = not set, <0 = not supported, 10 = 10B version, 12 = 12B version, 16 =
                                          // 16B version
            int8_t writeBufferCmdSize;    // 0 = not set, <0 = not supported, 10 = 10B, 16 = 16B
            int8_t writeSameCmdSize;      // 0 = not set, <0 = not supported, 10 = 10B, 16 = 16B
            bool   writeSameDataOutRequired; // If true, NDOB bit must be 0 and data out must be sent with write same
                                             // commands.
        } scsiHacks;
        // ATA Hacks refer to SAT translation issues or workarounds.
        struct
        {
            /*This comment breaks down each ATA passthrough hack based on the output short-names from
            openSeaChest_PassthroughTest SCTSM - smartCommandTransportWithSMARTLogCommandsOnly A1 -
            useA1SATPassthroughWheneverPossible (This hack is obsolete now as A1 is the default with an automatic
            software retry now) NA1 - a1NeverSupported A1EXT - a1ExtCommandWhenPossible RS - returnResponseInfoSupported
            RSTD - returnResponseInfoNeedsTDIR
            RSIE - returnResponseIgnoreExtendBit
            TSPIU - alwaysUseTPSIUForSATPassthrough
            CHK - alwaysCheckConditionAvailable
            FDMA - dmaModeSelection (ATA_DMA_SEL_USE_DMA forces DMA; other values keep the default path)
            NDMA - dmaNotSupported
            PARTRTFR - partialRTFRs
            NORTFR - noRTFRsPossible
            MMPIO - multiSectorPIOWithMultipleMode
            SPIO - singleSectorPIOOnly
            ATA28 - ata28BitOnly
            NOMMPIO - noMultipleModeCommands
            MPTXFER - maxTransferLength (bytes)
            TPID - tpsiu on identify (limited use tpsiu)
            NCHK - do not use check condition bit at all
            CHKE - accepts the check condition bit, but returns empty data
            ATANVEMU - ata/nvme emulation (likely only realtek's chip right now). If this is set, the NVMe emulation
            will set basically only MN, SN, FWrev. DMA not supported, etc. Basically need to treat this as SCSI except
            for reading this data at this time.-TJE
            //Add more hacks below as needed to workaround other weird behavior for ATA passthrough.
            */
            bool smartCommandTransportWithSMARTLogCommandsOnly; // for USB adapters that hang when sent a GPL command to
                                                                // SCT logs, but work fine with SMART log commands
            // bool useA1SATPassthroughWheneverPossible;//For USB adapters that will only process 28bit commands with A1
            // and will NOT issue them with 85h
            bool a1NeverSupported;         // prevent retrying with 12B command since it isn't supported anyways.
            bool a1ExtCommandWhenPossible; // If this is set, when issuing an EXT (48bit) command, use the A1 opcode as
                                           // long as there are not ext registers that MUST be set to issue the command
                                           // properly. This is a major hack for devices that don't support the 85h
                                           // opcode.
            bool returnResponseInfoSupported;   // can send the SAT command to get response information for RTFRs
            bool returnResponseInfoNeedsTDIR;   // supports return response info, but must have T_DIR bit set for it to
                                                // work properly
            bool returnResponseIgnoreExtendBit; // Some devices support returning response info, but don't properly set
                                                // the extend bit, so this basically means copy extended RTFRs anyways.
            bool alwaysUseTPSIUForSATPassthrough; // some USBs do this better than others.
            bool alwaysCheckConditionAvailable;   // Not supported by all SAT translators. Don't set unless you know for
                                                  // sure!!!
            eATA_DMA_Selection dmaModeSelection; // Which DMA protocol to use for ATA passthrough. AUTO (default) keeps
                                                  // the discovery path as is; USE_DMA force-selects DMA mode instead of
                                                  // UDMA because the translator doesn't support UDMA passthrough modes.
            bool dmaNotSupported;           // DMA passthrough is not available of any kind.
            bool partialRTFRs; // This means only 28bit RTFRs will be able to be retrived by the device. This hack is
                               // more helpful for code trying different commands to filter capabilities than for trying
                               // to talk to the device.
            bool noRTFRsPossible; // This means on command responses, we cannot get any return task file registers back
                                  // from the device, so avoid commands that rely on this behavior
            bool multiSectorPIOWithMultipleMode; // This means that multisector PIO works, BUT only when a set multiple
                                                 // mode command has been sent first and it is limited to the multiple
                                                 // mode.
            bool singleSectorPIOOnly; // This means that the adapter only supports single sector PIO transfers
            bool ata28BitOnly; // This is for some devices where the passthrough only allows a 28bit command through,
                               // even if the target drive is 48bit
            bool noMultipleModeCommands; // This is to disable use read/write multiple commands if a bridge chip doesn't
                                         // handle them correctly.
            uint32_t maxTransferLength;  // ATA Passthrough max transfer length in bytes. This may be different than the
                                         // scsi translation max.
            bool limitedUseTPSIU; // This might work for certain other commands, but only identify device has been found
                                  // to show this. Using TPSIU on identify works as expected, but other data transfers
                                  // abort this.
            bool disableCheckCondition; // Set when check condition bit cannot be used because it causes problems
            bool checkConditionEmpty;   // Accepts the check condition bit, but returns empty data.
            bool possilbyEmulatedNVMe; // realtek's USB to M.2 adapter can do AHCI or NVMe. Since nothing changes in IDs
                                       // and it emulates ATA identify data, need this to work around how it reports.
                                       // -TJE
            bool knownRealtekUSB; // Set for bridges identified as a Realtek USB to NVMe/SATA adapter (by VID/PID or the
                                  // ATA path RTL9210 heuristic). Separate from possilbyEmulatedNVMe because branded
                                  // adapters (e.g. Seagate) also set that flag and still need SAT.
            bool smartEnabled;    // Override check of ATA word 85, bit0 since some USB adapters don't set this.
            eRetryPTType retryPassthroughType; // legacy-USB retry: if SAT identify fails with an
                                                // invalid-operation-code sense, re-issue identify
                                                // with the selected legacy passthrough instead of
                                                // exiting (RETRY_NONE = never retry). Needed for
                                                // some JMicron and IO Data adapters: newer ones may
                                                // support SAT, older only their legacy CDB.
            bool jmPTDevSet; // for JMicron's passthrough we need to set dev 0 or 1. This gets turned to true once set
            bool nonDataCountBroken;  // Implemented due to Broadcom HBA firmware bug. When issuing a non-data command
                                      // with non-zero count, it zeroes it to the drive. So this creates unexpected
                                      // behavior for numerous commands.
            bool nonDataLBABroken;    // Similar to above, but not observed. Just here in case we detect it as an issue.
            eNonDataTest nonDataTest; // 0 = not yet tested so before discovery has happened. -1 (default) is to be safe
                                      // and only allow zero values through when things work as we expect them to when
                                      // above hacks are set. 1 is to allow overriding and accept that things may not
                                      // work quite as expected on this device/adapter for any pass-through non-data
                                      // command. when above hacks are set or everything is working properly
            bool nonDataTestFromAdapterID; // nonDataTest was stamped from adapter-profile prior knowledge at open
                                           // (the fixed-sense-format skip path) instead of the six-NOP discovery
                                           // probe; per-command SAT messages may stay quiet for it
                                      // and only allow zero values through when things work as we expect them to when
                                      // above hacks are set. 1 is to allow overriding and accept that things may not
                                      // work quite as expected on this device/adapter for any pass-through non-data
                                      // command. when above hacks are set or everything is working properly
            eSATFixedFormatSenseHack fixedSenseHack; // Various methods to handle fixed format sense data responses from
                                                     // SATLs which may or may not implement the standard correctly.
            eSAT_Fixed_Sense_Format fixedSenseFormat; // Prior knowledge of the RTFR location in fixed-format sense data.
                                                      // TEST_WITH_NOP (default) runs the NOP test on open; the fixed values
                                                      // skip it for known devices/hardware.
            bool identAndSmartOnly;     // IDSM: IDENTIFY + SMART-class commands are all this adapter reliably
                                        // forwards; keep every other passthrough in its probe-driven state
            uint8_t satPortProtocolOverride; // per-port SAT 12B CDB[1] PROTOCOL override (e.g. ASM1352R: port0 0Dh /
                                             // port1 0Eh). 0 = no override; PT stays SAT.
        } ataPTHacks;
        // NVMe Hacks
        struct
        {
            // This is here mostly for vendor unique NVMe passthrough capabilities.
            // This structure may also be useful for OSs that have limited capabilities
            /* This comment describes the translation of fields from openSeaChest_PassthroughTest to the hacks in the
            structure below LIMPT - limitedPassthroughCapabilities IDGLP - this means setting the bools for identify and
            getLotpage to true, but none of the other commands.
            TODO: This part of the passthrough test is far from complete. Many of the listed commands are based on
            looking at limited IOCTLs in some OSs or other documentation that indicates not all commands are possible in
            a given OS. These were added to ensure it is easier to add support in the future, but are not fully
            implemented at this time. Some of the limited commands are setup properly in Windows 10 vs Windows PE/RE
            since there are different capabilities between these OS configurations as documented by MSFT.
            */
            bool limitedPassthroughCapabilities; // If this is set to true, this means only certain commands can be
                                                 // passed through to the device. (See below struct, only populated when
                                                 // this is true, otherwise assume all commands work)
            struct
            { // This structure will hold which commands are available to passthrough if the above
              // "limitedPassthroughCapabilities" boolean is true, otherwise this structure should be ignored.
                bool identifyGeneric; // can "generically" send any identify command with any cns value. This typically
                                      // means any identify can be sent, not just controller and namespace. Basically
                                      // CNS field is available.
                bool identifyController;
                bool identifyNamespace;
                bool getLogPage;
                bool format;
                bool getFeatures;
                bool firmwareDownload;
                bool firmwareCommit;
                bool vendorUnique;
                bool deviceSelfTest;
                bool sanitize; // any sanitize command
                bool namespaceManagement;
                bool namespaceAttachment;
                bool setFeatures; // this does not have granularity for which features at this time!!!
                bool miSend;
                bool miReceive;
                bool securitySend;
                bool securityReceive;
                bool formatUserSecureErase;   // format with ses set to user erase
                bool formatCryptoSecureErase; // format with ses set to crypto erase
                bool sanitizeCrypto;          // Sanitize crypto erase is supported
                bool sanitizeBlock;           // Sanitize block erase is supported
                bool sanitizeOverwrite;       // Sanitize overwrite erase is supported
                // As other passthroughs are learned with different capabilities, add other commands that ARE supported
                // by them here so that other layers of code can know what capabilities a given device has.
            } limitedCommandsSupported;
            // uint8_t reserved[1];//padd out above bools to 8 byte boundaries
            uint32_t maxTransferLength;
            uint32_t nvmepadding; // padd 4 more bytes after transfer length to keep 8 byte boundaries
        } nvmePTHacks;
    } passthroughHacks;

    typedef struct s_driveInfo
    {
        eMediaType       media_type;
        eDriveType       drive_type;
        eInterfaceType   interface_type;
        eZonedDeviceType zonedType;          // most drives will report ZONED_TYPE_NOT_ZONED
        uint32_t         deviceBlockSize;    // This is the logical block size reported by the drive
        uint32_t         devicePhyBlockSize; // This is the physical block size reported by the drive.
        uint32_t         dataTransferSize;   // this is obsolete! Do not use this
        uint16_t sectorAlignment; // This will usually be set to 0 on newer drives. Older drives may set this alignment
                                  // differently
        uint8_t  padd0[2];
        uint64_t deviceMaxLba;
        char     serialNumber[SERIAL_NUM_LEN + 1];
        uint8_t  padd1[7];
        char     T10_vendor_ident[T10_VENDOR_ID_LEN + 1];
        uint8_t  padd2[7];
        char     product_identification[MODEL_NUM_LEN + 1]; // not INQ
        uint8_t  padd3[7];
        char     product_revision[FW_REV_LEN + 1];
        uint8_t  padd4[7];
        uint64_t worldWideName;
        union
        {
            uint8_t raw[8192];
            tAtaIdentifyData
                ata; // NOTE: This will automatically be byte swapped when saved here on big-endian systems for
                     // compatibility will all kinds of bit checks of the data throughout the code at this time. Use a
                     // separate buffer if you want the completely raw data without this happening. - TJE
            nvmeIdentifyData nvme;
            // reserved field below is set to 8192 because nvmeIdentifyData structure holds both controller and
            // namespace data which are 4k each
            uint8_t
                reserved[8192]; // putting this here to allow some compatibility when NVMe passthrough is NOT enabled.
        } IdentifyData;         // THis MUST be at an even 8 byte offset to be accessed correctly!!!
        tVpdData      scsiVpdData;      // Intentionally not part of the above IdentifyData union
        ataReturnTFRs lastCommandRTFRs; // This holds the RTFRs for the last command to be sent to the device. This is
                                        // not necessarily the last function called as functions may send multiple
                                        // commands to the device.
        struct
        {
            bool    validData; // must be true for any other fields to be useful
            uint8_t senseKey;
            uint8_t additionalSenseCode;
            uint8_t additionalSenseCodeQualifier;
            uint8_t padd[4];
        } ataSenseData;
        uint8_t lastCommandSenseData[SPC3_SENSE_LEN]; // This holds the sense data for the last command to be sent to
                                                      // the device. This is not necessarily the last function called as
                                                      // functions may send multiple commands to the device.
        bool    dpoFUAvalid;
        bool dpoFUA; // for use in cmds.h read/write functions. May be useful elsewhere too. This is not initialized by
                     // fill drive info at this time. It is populated when calling read_LBA or write_LBA.
        uint8_t padd5[2];
        struct
        {
            uint32_t lastNVMeCommandSpecific; // DW0 of command completion. Not all OS's return this so it is not always
                                              // valid...only really useful for SNTL when it is used. Linux, Solaris,
                                              // FreeBSD, UEFI. Windows is the problem child here.
            uint32_t lastNVMeStatus;          // DW3 of command completion. Not all OS's return this so it is not always
                                     // valid...only really useful for SNTL when it is used. Linux, Solaris, FreeBSD,
                                     // UEFI. Windows is the problem child here.
        } lastNVMeResult;
        bridgeInfo  bridge_info;
        adapterInfo adapter_info;
        driverInfo  driver_info;
        ataOptions  ata_Options;
        uint64_t    lastCommandTimeNanoSeconds; // The time the last command took in nanoseconds
        softwareSATFlags
                 softSATFlags; // This is used by the software SAT translation layer. DO NOT Update this directly. This
                               // should only be updated by the lower layers of opensea-transport.
        uint32_t defaultTimeoutSeconds; // If this is not set (set to zero), a default value of 15 seconds will be used.
        uint8_t  padd6[4];
        union
        {
            uint32_t namespaceID; // This is the current namespace you are talking with. If this is zero, then this
                                  // value is invalid. This may not be available on all OS's or driver interfaces
            uint32_t lun;         // Logical unit number for SCSI. Not currently populated.
        };
        uint8_t currentProtectionType; // Useful for certain operations. Read in readCapacityOnSCSI. TODO: NVMe
        uint8_t piExponent;            // Only valid for protection types 2 & 3 I believe...-TJE
        uint8_t scsiVersion; // from STD Inquiry. Can be used elsewhere to help filter capabilities. NOTE: not an exact
                             // copy for old products where there was also EMCA and ISO versions. Set to ANSI version
                             // number in those cases.
        union
        {
            uint32_t numberOfLUs;        // number of logical units on the device
            uint32_t numberOfNamespaces; // number of namespaces on the controller
        };
        // 9304 bytes to make divisible by 8
        passthroughHacks passThroughHacks;
    } driveInfo;

    // Sets the default command timeout value in tDevice
    // If timeoutSeconds is set to zero, a default value of 15 seconds will be used.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API eReturnValues set_tDevice_Default_Command_Timeout(tDevice* M_NONNULL device,
                                                                            const uint32_t     timeoutSeconds);

    // Gets the default command timeout value in tDevice. If this is zero, a default value of 15 seconds will be used.
    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API uint32_t get_tDevice_Default_Command_Timeout(const tDevice* M_NONNULL device);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API M_CONST_FUNC uint32_t
    get_Maximum_Command_Timeout_Seconds(M_ATTR_UNUSED const tDevice* M_NONNULL device) M_UNSEQUENCED;

    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_tDevice_Last_Command_Completion_Time_NS(tDevice* M_NONNULL device,
                                                                           const uint64_t     timeNanoSeconds);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API uint64_t get_tDevice_Last_Command_Completion_Time_NS(const tDevice* M_NONNULL device)
        M_REPRODUCIBLE;

#if defined(UEFI_C_SOURCE)
    typedef enum eUEFIPassthroughTypeEnum
    {
        UEFI_PASSTHROUGH_UNKNOWN,
        UEFI_PASSTHROUGH_SCSI,
        UEFI_PASSTHROUGH_SCSI_EXT,
        UEFI_PASSTHROUGH_ATA,
        UEFI_PASSTHROUGH_NVME,
    } eUEFIPassthroughType;
#endif

#if defined(_WIN32) && !defined(UEFI_C_SOURCE)
    // These are here instead of a Windows unique file due to messy includes.
    // We should be able to find a better way to handle this kind of OS unique stuff in the future.
    typedef enum eWindowsIOCTLTypeEnum
    {
        WIN_IOCTL_NOT_SET = 0,         // this should only be like this when allocating memory...
        WIN_IOCTL_ATA_PASSTHROUGH,     // Set when using ATA Pass-through IOCTLs (direct and double buffered)
        WIN_IOCTL_SCSI_PASSTHROUGH,    // Set when using SCSI Pass-through IOCTLs (direct and double buffered)
        WIN_IOCTL_SCSI_PASSTHROUGH_EX, // Set when using SCSI Pass-through IOCTLs (direct and double buffered) //Win 8
                                       // and newer only! You can set this to force using the EX passthrough in Win8,
                                       // BUT not many drivers support this and it will automatically be used for 32
                                       // byte CDBs when supported...that's the only real gain right now. - TJE
        WIN_IOCTL_SMART_ONLY, // Only the legacy SMART command IOCTL is supported, so only ATA identify and SMART
                              // commands are available
        WIN_IOCTL_IDE_PASSTHROUGH_ONLY, // Only the old & undocumented IDE pass-through is supported. Do not use this
                                        // unless absolutely nothing else works.
        WIN_IOCTL_SMART_AND_IDE, // Only the legacy SMART and IDE IOCTLs are supported, so 28bit limitations abound
        WIN_IOCTL_STORAGE_PROTOCOL_COMMAND, // Win10 + only. Should be used with NVMe. Might work with SCSI or ATA, but
                                            // that is unknown...development hasn't started for this yet. Just a
                                            // placeholder - TJE
        WIN_IOCTL_BASIC, // Very basic and does no real pass-through commands. It just reports enough data to keep
                         // things more or less "happy". Calling into other MSFT calls to do everything necessary. SCSI
                         // only device type at this time. - TJE
    } eWindowsIOCTLType;

    typedef enum eWindowsIOCTLMethodEnum
    {
        WIN_IOCTL_DEFAULT_METHOD,
        WIN_IOCTL_FORCE_ALWAYS_DIRECT,
        WIN_IOCTL_FORCE_ALWAYS_DOUBLE_BUFFERED,
        WIN_IOCTL_MAX_METHOD
    } eWindowsIOCTLMethod;
#endif // defined (_WIN32) && !defined(UEFI_C_SOURCE)

#if defined(_AIX)
    // AIX specific structures/enums/etc
    typedef enum eAIXPassthroughTypeEnum
    {
        AIX_PASSTHROUGH_NOT_SET = 0,
        AIX_PASSTHROUGH_SCSI,
        AIX_PASSTHROUGH_IDE_ATA,
        AIX_PASSTHROUGH_IDE_ATAPI,
        AIX_PASSTHROUGH_SATA,
        AIX_PASSTHROUGH_NVME,
    } eAIXPassthroughType;

    typedef enum eAIXAdapterTypeEnum
    {
        AIX_ADAPTER_UNKNOWN = 0,
        AIX_ADAPTER_SCSI, // as in parallel SCSI
        AIX_ADAPTER_IDE,
        AIX_ADAPTER_SAS,
        AIX_ADAPTER_SATA,
        AIX_ADAPTER_FC, // fibre channel
        AIX_ADAPTER_USB,
        AIX_ADAPTER_VSCSI,
        AIX_ADAPTER_ISCSI,
        AIX_ADAPTER_DASD,
        AIX_ADAPTER_NVME,
    } eAIXAdapterType;
#endif //_AIX

#if defined(__NetBSD__) || defined(__OpenBSD__)
    typedef enum eBSDPassthroughTypeEnum
    {
        BSD_PASSTHROUGH_NOT_SET = 0,
        BSD_PASSTHROUGH_SCSI,
        BSD_PASSTHROUGH_ATA,
        // TODO: NVMe
    } eBSDPassthroughType;
#endif // __NetBSD__ || __OpenBSD__

    // forward declare csmi info to avoid including csmi_helper.h
    typedef struct s_csmiDeviceInfo csmiDeviceInfo, *ptrCsmiDeviceInfo;

    static M_INLINE void safe_free_csmi_dev_info(csmiDeviceInfo * M_NULLABLE * M_NULLABLE csmidevinfo)
    {
        safe_free_core(M_REINTERPRET_CAST(void**, csmidevinfo));
    }

    // forward declare cciss device
    typedef struct s_cissDeviceInfo cissDeviceInfo, *ptrCissDeviceInfo;

    static M_INLINE void safe_free_ciss_dev_info(cissDeviceInfo * M_NULLABLE * M_NULLABLE cissdevinfo)
    {
        safe_free_core(M_REINTERPRET_CAST(void**, cissdevinfo));
    }

    typedef enum eHandleOpenFlagsEnum
    {
        HANDLE_FLAGS_DEFAULT,
        HANDLE_FLAGS_EXCLUSIVE
    } eHandleOpenFlags;

#if defined(_WIN32)
    typedef DWORD lasterror_t; // GetLastError in Windows
#else
typedef errno_t lasterror_t; // errno in POSIX OSs
#endif

    typedef struct s_fileSystemInfo
    {
        bool fileSystemInfoValid; // This must be set to true for the other bools to have any meaning. This is here
                                  // because some OS's may not have support for detecting this information
        union
        {
            bool hasFileSystem; //[deprecated], use the hasActiveFileSystem below. This will only be true for
                                // filesystems the current OS can detect. Ex: Windows will only set this for mounted
                                // volumes it understands (NTFS, FAT32, etc). Linux may set this for more filesystem
                                // types since it can handle more than Windows by default
            bool hasActiveFileSystem; // This is a bit more clear that the filesystem detected was mounted and is in
                                      // use within the OS.
        };
        bool isSystemDisk; // This will be set if the drive has a file system and the OS is running off of it. Ex:
                           // Windows' C:\Windows\System32, Linux's / & /boot, etc
    } fileSystemInfo;

    typedef struct s_devicePowerDescriptor
    {
        bool     valid; // Indicates if the power descriptor is valid
        bool     idleSupported;
        bool     wakeSupported;
        bool     reservedBool1;
        uint32_t idleTimeMS;       // Idle time in milliseconds
        uint8_t reservedArray[24]; // Not sure if/when we will need to expand this in some capacity...reserving data for
                                   // now. - TJE
    } devicePowerDescriptor;

#define OS_COMMON_HANDLE_NAME_LEN          (30)

#define OS_HANDLE_NAME_MAX_LENGTH          256
#define OS_HANDLE_FRIENDLY_NAME_MAX_LENGTH OS_COMMON_HANDLE_NAME_LEN
#define OS_SECOND_HANDLE_NAME_LENGTH       OS_COMMON_HANDLE_NAME_LEN
#define OS_THIRD_HANDLE_NAME_LENGTH        OS_COMMON_HANDLE_NAME_LEN

#if defined(__linux__) && !defined(VMK_CROSS_COMP)
    //! \enum eLinuxHandleType
    //! \brief Enum representing different Linux handle types.
    //!
    //! This enum defines various Linux handle types supported by the application.
    M_DECLARE_ENUM(eLinuxHandleType,
                   /*!< Unknown Linux handle type. */
                   LINUX_HANDLE_TYPE_UNKNOWN,
                   /*!< SCSI generic (sg) handle type. */
                   LINUX_HANDLE_TYPE_SG,
                   /*!< Block SCSI generic (bsg) handle type. */
                   LINUX_HANDLE_TYPE_BSG,
                   /*!< Block (sd) handle type. */
                   LINUX_HANDLE_TYPE_SD,
                   /*!< Add more Linux handle types here as we add support for them in our libraries. */
    );
#endif
    // \struct typedef struct s_OSDriveInfo
    typedef struct s_OSDriveInfo
    {
        char     name[OS_HANDLE_NAME_MAX_LENGTH];                  // handle name (string)
        char     friendlyName[OS_HANDLE_FRIENDLY_NAME_MAX_LENGTH]; // Handle name in a shorter/more friendly format.
                                                                   // Example: name=\\.\PHYSICALDRIVE0 friendlyName=PD0
        eOSType  osType;                                           // useful for lower layers to do OS specific things
        uint16_t minimumAlignment; // This is a power of 2 value representing the byte alignment required. 0 - no
                                   // requirement, 1 - single byte alignment, 2 - word, 4 - dword, 8 - qword, 16 -
                                   // 128bit aligned
        uint16_t lockCount;        // Tracks lock/unlock requests.
#if defined(UEFI_C_SOURCE)
        EFI_HANDLE   fd;
        EFI_DEV_PATH devicePath; // This type being used is a union of all the different possible device paths. - This
                                 // is 48 bytes
        eUEFIPassthroughType passthroughType;
        union _uefiAddress
        {
            struct _scsiAddress
            {
                uint32_t target;
                uint64_t lun;
            } scsi;
            struct _scsiExtAddress
            {
                uint8_t  target[TARGET_MAX_BYTES];
                uint64_t lun;
            } scsiEx;
            struct _ataAddress
            {
                uint16_t port;
                uint16_t portMultiplierPort;
            } ata;
            struct _nvmeAddress
            {
                uint32_t namespaceID;
            } nvme;
            uint8_t raw[24];
        } address;
        uint16_t controllerNum; // used to figure out which controller the above address applies to.
        uint8_t  paddUEFIAddr[2];
#elif defined(__linux__)
#    if defined(VMK_CROSS_COMP)
    /**
     * In VMWare we discover or send IOCTL to NVMe throught NDDK.
     * So we will need 2 different handle for NVMe_IO and SG_IO
     *
     * @author 521852 (8/27/2018)
     */
    int                 fd;
    struct nvme_handle* nvmeFd;
#    else
    int              fd; // primary handle
    eLinuxHandleType fdType;
#    endif
    bool scsiAddressValid; // will be true if the SCSI address is a valid address
    struct
    {
        uint8_t host;    // AKA SCSI adapter #
        uint8_t channel; // AKA bus
        uint8_t target;  // AKA id number
        uint8_t lun;     // logical unit number
    } scsiAddress;
    bool secondHandleValid; // must be true for remaining fields to be used.
    char secondName[OS_SECOND_HANDLE_NAME_LENGTH];
    char secondFriendlyName[OS_SECOND_HANDLE_NAME_LENGTH];
#    if !defined(VMK_CROSS_COMP)
    bool thirdHandleValid; // must be true for remaining fields to be used.
    char thirdName[OS_THIRD_HANDLE_NAME_LENGTH];
    char thirdFriendlyName[OS_THIRD_HANDLE_NAME_LENGTH];
#    endif
#    if defined(VMK_CROSS_COMP)
    /**
     * In VMWare we discover or send IOCTL to NVMe throught NDDK.
     * So we will need 2 different handle for NVMe_IO and SG_IO
     *
     * @author 521852 (8/27/2018)
     */
    int                 fd2;
    struct nvme_handle* M_NULLABLE nvmeFd2;
#    else
    bool             fd2Opened; // Ex: fd = sg/bsg handle opened, fd2 = sd handle opened.
    int              fd2;       // second handle. Ex: fd = sg/bsg handle opened, fd2 = sd handle opened.
    eLinuxHandleType fd2Type;   // handle type for the second handle (fd2)
    bool             fd3Opened; // Ex: fd = bsg handle opened, fd3 = sg handle opened.
    int              fd3;       // third handle. Ex: fd = bsg handle opened, fd3 = sg handle opened.
    eLinuxHandleType fd3Type;   // handle type for the third handle (fd3)
#    endif
    struct
    {
        bool    driverVersionValid;
        uint8_t majorVersion;
        uint8_t minorVersion;
        uint8_t revision;
    } sgDriverVersion;
#    if defined(VMK_CROSS_COMP)
    uint8_t paddSG[35]; // TODO: need to change this based on size of NVMe handle for VMWare.
#    else
    uint8_t paddSG[35];
#    endif
#elif defined(_WIN32)
    HANDLE M_NONNULL  fd;
    HANDLE M_NULLABLE scsiSRBHandle; // To support for SCSI SRB IOCTLs (miniport) that use this same handle type
                                     // (\\.\SCSI<pathId>:)
    SCSI_ADDRESS      scsi_addr;
    uint32_t          os_drive_number;
    int           srbtype; // this will be used to filter when a controller supports the new SCSI PassThrough EX IOCTLs
    unsigned long alignmentMask; // save the alignment mask. This may be needed on some controllers....not currently
                                 // used but SHOULD be added later for the SCSI IOCTL DIRECT EX
    eWindowsIOCTLType ioType;    // This will be set during get_Device so we know how to talk to the drive (Mostly for
                                 // ATA). Only change this if you know what you're doing.
    eWindowsIOCTLMethod
        ioMethod; // Use this to force using DIRECT or Double Buffered IOCTLs for each command. By default the library
                  // will decide...typically 16KiB or less will use double buffered for compatibility purposes. This is
                  // ignored for IDE and SMART IOCTLs since they are only double buffered.
    struct
    {
        bool
            smartIOSupported; // if this is false, nothing below this is valid. This just tracks whether the SMART IO is
                              // available or not. it will only be set when other ATA Pass-through methods fail. - TJE
        bool    ataIDsupported;   // EC command can be sent through this IO
        bool    atapiIDsupported; // A1 command can be sent through this IO
        bool    smartSupported;   // B0 command can be sent through this IO
        uint8_t deviceBitmap; // This specifies which channel the drive is on (PATA)...might need this for sending this
                              // IO on some legacy systems. See bIDEDeviceMap here
                              // https://msdn.microsoft.com/en-us/library/windows/hardware/ff554977(v=vs.85).aspx
    } winSMARTCmdSupport;
    struct
    {
        bool fwdlIOSupported;
        bool
            allowFlexibleUseOfAPI; // Set this to true to allow using the Win10 API for FWDL for any compatible download
                                   // commands. If this is false, the Win10 API will only be used on IDE_INTERFACE for
                                   // an ATA download command and SCSI interface for a supported Write buffer command.
                                   // If true, it will be used regardless of which command the caller is using. This is
                                   // useful for pure FW updates versus testing a specific condition.
        uint32_t
            payloadAlignment; // From MSDN: The alignment of the image payload, in number of bytes. The maximum is
                              // PAGE_SIZE. The transfer size is a mutliple of this size. Some protocols require at
                              // least sector size. When this value is set to 0, this means that this value is invalid.
        uint32_t maxXferSize; // From MSDN: The image payload maximum size, this is used for a single command
        // expand this struct if we need other data when we check for firmware download support on a device.
        struct
        {
            bool switchNoReset;         // 10.0.26100.0
            bool replaceAndSwitchReset; // 10.0.26100.0
            bool replaceExisting;       // 10.0.22621.0
            bool switchToExisting;      // always true
        } activateSupport;
    } fwdlIOsupport;
    uint32_t adapterMaxTransferSize; // Bytes. Returned by querying for adapter properties. Can be used to know when
                                     // trying to request more than the adapter or driver supports.
    bool openFabricsNVMePassthroughSupported; // If true, then nvme commands can be issued using the open fabrics NVMe
                                              // passthrough IOCTL
    bool intelNVMePassthroughSupported; // if true, this is a device that supports intel's nvme passthrough, but doesn't
                                        // show up as full features with CSMI as expected otherwise.
    bool fwdlMiniportSupported; // Miniport IOCTL for FWDL is supported. This should be in the structure above, but it
                                // is here for compatibility at this time - TJE
    HANDLE M_NULLABLE forceUnitAccessRWfd; // used for os_read and os_Write when using the force unit access option
    uint32_t volumeBitField; // This is a bitfield that is stored to prevent rereading, mounting, waking all systems on
                             // the system. Since we read this up front, this will be stored so taht each partition on a
                             // device can be unmouted later if necessary. - TJE
    uint8_t  adapterDescBusType; // bus type reported in adapter descriptor
    uint8_t  deviceDescBusType;  // bus type reported in the device descriptor
// TODO: Store the device path! This may occasionally be useful to have. Longest one will probably be no more that
// MAX_DEVICE_ID_LEN characters. (This is defined as 200) padding to keep same size as other OSs. This is to keep things
// similar across OSs. Variable sizes based on 32 vs 64bit since handle is a void*
#    if defined(_WIN64)
    uint8_t paddWin[32];
#    else
    uint8_t paddWin[44];
#    endif // Win64 for padding
#elif defined(__FreeBSD__) || defined(__DragonFly__)
    int fd; // used when cam is not being used (legacy ATA or NVMe IO without CAM....which may not be supported, but
            // kept here just in case)
    struct cam_device* M_NULLABLE cam_dev; // holds fd inside for CAM devices among other information
#    if defined(__x86_64__) || defined(__amd64__) || defined(__aarch64__) || defined(__ia64__) ||                      \
        defined(__itanium__) || defined(__powerpc64__) || defined(__ppc64__) || defined(__spark__)
    uint8_t freeBSDPadding[102]; // padding on 64bit OS
#    else
    uint8_t freeBSDPadding[106]; // padding on 32bit OS
#    endif
#elif defined(_AIX)
    int  fd;     // rhdisk handle
    int  ctrlfd; // handle to the controller (required for NVMe, may not be used for SCSI/SATA)
    bool ctrlfdValid;
    bool diagnosticModeFlagInUse; // handle was opened with the diagnostic mode flag set, which allows some other IOCTLs
                                  // which require this flag-TJE
    uint64_t scsiID;
    uint64_t lunID; // nvme namespace for NVME devices-TJE
    eAIXPassthroughType
        ptType; // used to route the command to the correct passthrough for the device/controller combination
    eAIXAdapterType
             adapterType; // can be helpful as there are some minor differences in required fields between adapter types
    uint32_t maxXferLength;  // maximum transfer length that was reported by the controller
    uint8_t  aixPadding[76]; // padding the structure out to keep same size as other OSs
#elif defined(__sun)
    int      fd;
    uint32_t adapterMaxTransferSize;
    bool     secondHandleValid; // must be true for remaining fields to be used.
    char     secondName[OS_SECOND_HANDLE_NAME_LENGTH];
    char     secondFriendlyName[OS_SECOND_HANDLE_NAME_LENGTH];
    uint8_t  otherPadd[50];
#elif defined(__NetBSD__) || defined(__OpenBSD__)
    int                 fd;
    eBSDPassthroughType passthroughType;
    int                 addresstype;
    int                 bus;
    int                 target;
    int                 lun;
#elif defined(__hpux)
    int  fd;
    bool persistentDev;
#else                                // OS preprocessor checks
    int     fd; // some other nix system that only needs a integer file handle
    uint8_t otherPadd[110];
#endif                               // OS preprocessor checks
        bool osReadWriteRecommended; // This will be set to true when it is recommended that OS read/write calls are
                                     // used instead of IO read/write (typically when using SMART or IDE IOCTLs in
                                     // Windows since they may not work right for read/write)
        lasterror_t last_error; // This is the last error from the OS specific calls. This is not cleared automatically,
                                // so it will hold the last error until it is overwritten by another OS call.
        fileSystemInfo fileSystemInfo; // holds filesystem related information
        ptrCsmiDeviceInfo M_NULLABLE
            csmiDeviceData; // This is a pointer because it will only be allocated when CSMI is supported. This is also
                            // used by Intel RST NVMe passthrough which is basically an extension of CSMI
        ptrCissDeviceInfo M_NULLABLE cissDeviceData; // This pointer is allocated only when CCISS is supported.
        eHandleOpenFlags             handleFlags;    // keeps track of the flags used when the handle was opened.
        uint8_t                      padd[2];        // padd to multiple of 8 bytes
        devicePowerDescriptor        powerDesc;      // Holds the power descriptor information for the device
    } OSDriveInfo;

    //! \fn size_t get_Device_IO_Minimum_Alignment(const tDevice* M_NONNULL device)
    //! \brief gets the minimum alignment value for memory allocations and IO needed for issuing IO/passthrough
    //! \details Some passthroughs or drivers require a minimum alignment value for the buffer otherwise it will
    //! fail to send the command or return an error. This function returns the minimum alignment value needed for
    //! the given device. This is based on the OS, driver, and passthrough capabilities at the low-level.
    //! \param device - the device to check
    //! \return the minimum alignment value in bytes. This will be a power of 2 value. Returns 0 only when device
    //! is a null pointer, otherwise it will return at least sizeof(void*).
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC size_t
    get_Device_IO_Minimum_Alignment(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_IO_Minimum_Alignment(tDevice* M_NONNULL device, size_t alignment);

    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC eHandleOpenFlags
    get_Device_Handle_Open_Flags(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_Handle_Open_Flags(tDevice* M_NONNULL device, eHandleOpenFlags flags);

    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC const char* M_NULLABLE
    get_Device_Handle_Name(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_NULL_TERM_STRING(2)
    OPENSEA_TRANSPORT_API bool set_Device_Handle_Name(tDevice* M_NONNULL device, const char* M_NULLABLE name);

    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API const char* M_NULLABLE
    get_Device_Handle_Friendly_Name(const tDevice* M_NONNULL device);

    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_NULL_TERM_STRING(2)
    OPENSEA_TRANSPORT_API bool set_Device_Handle_Friendly_Name(tDevice* M_NONNULL device, const char* M_NULLABLE name);

#define DEFAULT_DISCOVERY  0
#define FAST_SCAN          1 // Gets the basic information for a quick scan like SeaChest displays on the command line.
#define DO_NOT_WAKE_DRIVE  2 // e.g OK to send commands that do NOT access media
#define NO_DRIVE_CMD       3
#define OPEN_HANDLE_ONLY   4
#define BUS_RESCAN_ALLOWED BIT15 // this may wake the drive!
    // Flags below are bitfields...so multiple can be set. Flags above should be checked by only checking the first word
    // of this enum.
#define FORCE_ATA_PIO_ONLY                                                                                             \
    BIT16 // troubleshooting option to only send PIO versions of commands (used in get_Device/fill_Drive_Info).
#define FORCE_ATA_DMA_SAT_MODE                                                                                         \
    BIT17 // troubleshooting option to send all DMA commands with protocol set to DMA in SAT CDBs
#define FORCE_ATA_UDMA_SAT_MODE                                                                                        \
    BIT18 // troubleshooting option to send all DMA commands with protocol set to DMA in SAT CDBs
#define GET_DEVICE_FUNCS_IGNORE_CSMI                                                                                   \
    BIT19 // use this bit in get_Device_Count and get_Device_List to ignore CSMI devices.
#define GET_DEVICE_FUNCS_VERBOSE_COMMAND_NAMES   BIT20 // matches v2
#define GET_DEVICE_FUNCS_VERBOSE_COMMAND_VERBOSE BIT21 // matches v3
#define GET_DEVICE_FUNCS_VERBOSE_BUFFERS         BIT22 // matches v4
#define HANDLE_RECOMMEND_EXCLUSIVE_ACCESS                                                                              \
    BIT23 // try to open with exclusive, but if it fails, will complete without error and default permissions.
#define HANDLE_REQUIRE_EXCLUSIVE_ACCESS                                                                                \
    BIT24 // must be able to open with exclusive access, otherwise this will return a failure code.

    typedef eReturnValues (*issue_io_func)(void* M_NONNULL);

#define DEVICE_BLOCK_VERSION (13)

    // verification for compatibility checking
    typedef struct s_versionBlock
    {
        uint32_t size;    // size of enclosing structure
        uint32_t version; // version of enclosing structure
    } versionBlock;

    // \struct typedef struct _tDevice
    typedef struct s_tDevice
    {
        versionBlock     sanity;
        OSDriveInfo      os_info;
        driveInfo        drive_info;
        void* M_NULLABLE raid_device;
        issue_io_func M_NULLABLE
            issue_io; // scsi IO function pointer for raid or other driver/custom interface to send commands
        issue_io_func M_NULLABLE
                 issue_nvme_io; // nvme IO function pointer for raid or other driver/custom interface to send commands
        uint64_t dFlags;
        eVerbosityLevels deviceVerbosity;
        uint32_t         delay_io;            // milliseconds
        FILE* M_NULLABLE verboseOutputStream; // can be a real file, stdout, stderr, a pipe, etc.
    } tDevice;



    // Provenance check masks over the hackSources word (ePassthroughHackSource flags). Deliberately cast-free:
    // the plain flag OR stays int-typed in non-Clang toolchains (flag enums otherwise need a cast), so C and C++
    // consumers can use these masks without any cast at the usage sites.
    #define PH_REPORTED_ID_MASK (PH_BY_ADAPTER_ID | PH_BY_DEVICE_REPORTED | PH_BY_HEURISTIC)
    #define PH_OS_DISCOVERY_MASK (PH_BY_OS_DISCOVERY | PH_BY_PROBE | PH_RUNTIME_STATE)
    // PH_DATA_UNVERIFIED (data-quality marker) and PH_BY_ADAPTER_DEFAULT (USB lookup-miss safety net -
    // identity unknown) sit in neither mask on purpose: a safety-net stamp is not identity knowledge.

    M_PARAM_RO(1)
    static M_INLINE bool has_Reported_ID_Provenance(const tDevice* M_NONNULL device)
    {
        return (device->drive_info.passThroughHacks.hackSources & PH_REPORTED_ID_MASK) != PH_NONE;
    }

    M_PARAM_RO(1)
    static M_INLINE bool has_OS_Discovery_Provenance(const tDevice* M_NONNULL device)
    {
        return (device->drive_info.passThroughHacks.hackSources & PH_OS_DISCOVERY_MASK) != PH_NONE;
    }

    M_PARAM_RO(1)
    static M_INLINE bool has_Unverified_Provenance(const tDevice* M_NONNULL device)
    {
        return (device->drive_info.passThroughHacks.hackSources & PH_DATA_UNVERIFIED) != PH_NONE;
    }

    M_PARAM_RO(1)
    static M_INLINE bool has_Any_Provenance(const tDevice* M_NONNULL device)
    {
        return device->drive_info.passThroughHacks.hackSources != PH_NONE;
    }

    // The getters and setters for passthrough hacks, exported through the transport API (no M_INLINE).
    // The TDEV_ACCESSOR_* macros below emit prototypes only; the call site supplies the terminating ';'.
    // Matching definitions live in src/tdevice_accessors.c, which re-#defines these same macro names as
    // full definitions taking (name, expr) so one signature pattern covers both sides and only the field
    // expression comes from the definition side. Setters assign the field AND OR the source flag into the
    // passThroughHacks.hackSources provenance word (latching: bits accumulate for the session, cleared only
    // by the tDevice zero-init at discovery); the PH_*_MASK predicates above test it.
    //
    // The source provenance parameter is specific to the passthrough-hacks layer: it is the only
    // tDevice section that records which source set each hack. The future layered per-substructure
    // TDEV_ accessors take plain (device, val) setter and (device) getter signatures with no provenance parameter.

    #define TDEV_ACCESSOR_BOOL_SETTER(name)                                                                     \
        M_PARAM_RW(1)                                                                                      \
        OPENSEA_TRANSPORT_API void name(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    #define TDEV_ACCESSOR_BOOL_GETTER(name)                                                                     \
        M_PARAM_RO(1)                                                                                      \
        OPENSEA_TRANSPORT_API M_PURE_FUNC bool name(const tDevice* M_NONNULL device)
    #define TDEV_ACCESSOR_U32_SETTER(name)                                                                     \
        M_PARAM_RW(1)                                                                                      \
        OPENSEA_TRANSPORT_API void name(tDevice* M_NONNULL device, const uint32_t val, const ePassthroughHackSource source)
    #define TDEV_ACCESSOR_U32_GETTER(name)                                                                     \
        M_PARAM_RO(1)                                                                                      \
        OPENSEA_TRANSPORT_API M_PURE_FUNC uint32_t name(const tDevice* M_NONNULL device)
    #define TDEV_ACCESSOR_I8_SETTER(name)                                                                     \
        M_PARAM_RW(1)                                                                                      \
        OPENSEA_TRANSPORT_API void name(tDevice* M_NONNULL device, const int8_t val, const ePassthroughHackSource source)
    #define TDEV_ACCESSOR_I8_GETTER(name)                                                                     \
        M_PARAM_RO(1)                                                                                      \
        OPENSEA_TRANSPORT_API M_PURE_FUNC int8_t name(const tDevice* M_NONNULL device)
    #define TDEV_ACCESSOR_U8_SETTER(name)                                                                     \
        M_PARAM_RW(1)                                                                                      \
        OPENSEA_TRANSPORT_API void name(tDevice* M_NONNULL device, const uint8_t val, const ePassthroughHackSource source)
    #define TDEV_ACCESSOR_U8_GETTER(name)                                                                     \
        M_PARAM_RO(1)                                                                                      \
        OPENSEA_TRANSPORT_API M_PURE_FUNC uint8_t name(const tDevice* M_NONNULL device)
    #define TDEV_ACCESSOR_ENUM_SETTER(name, typ)                                                                     \
        M_PARAM_RW(1)                                                                                      \
        OPENSEA_TRANSPORT_API void name(tDevice* M_NONNULL device, const typ val, const ePassthroughHackSource source)
    #define TDEV_ACCESSOR_ENUM_GETTER(name, typ)                                                                     \
        M_PARAM_RO(1)                                                                                      \
        OPENSEA_TRANSPORT_API M_PURE_FUNC typ name(const tDevice* M_NONNULL device)


    //! \fn void set_Hack_Generic_Passthrough_Type(tDevice* M_NONNULL device, const ePassthroughType val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.passthroughType field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_ENUM_SETTER(set_Hack_Generic_Passthrough_Type, ePassthroughType);

    //! \fn ePassthroughType get_Hack_Generic_Passthrough_Type(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.passthroughType field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_ENUM_GETTER(get_Hack_Generic_Passthrough_Type, ePassthroughType);

    //! \fn void set_Hack_Generic_Test_Unit_Ready_After_Failure(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.testUnitReadyAfterAnyCommandFailure field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_Generic_Test_Unit_Ready_After_Failure);

    //! \fn bool get_Hack_Generic_Test_Unit_Ready_After_Failure(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.testUnitReadyAfterAnyCommandFailure field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_Generic_Test_Unit_Ready_After_Failure);

    //! \fn void set_Hack_Generic_TURF_Value(tDevice* M_NONNULL device, const uint8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.turfValue field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_U8_SETTER(set_Hack_Generic_TURF_Value);

    //! \fn uint8_t get_Hack_Generic_TURF_Value(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.turfValue field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_U8_GETTER(get_Hack_Generic_TURF_Value);

    //! \fn void set_Hack_SCSI_Max_Xfer_Length(tDevice* M_NONNULL device, const uint32_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.maxTransferLength field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_U32_SETTER(set_Hack_SCSI_Max_Xfer_Length);

    //! \fn uint32_t get_Hack_SCSI_Max_Xfer_Length(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.maxTransferLength field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_U32_GETTER(get_Hack_SCSI_Max_Xfer_Length);

    //! \fn void set_Hack_SCSI_Unit_SN_Available(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.unitSNAvailable field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_Unit_SN_Available);

    //! \fn bool get_Hack_SCSI_Unit_SN_Available(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.unitSNAvailable field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_Unit_SN_Available);

    //! \fn void set_Hack_SCSI_RW_Available(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.readWrite.available field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_RW_Available);

    //! \fn bool get_Hack_SCSI_RW_Available(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.readWrite.available field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_RW_Available);

    //! \fn void set_Hack_SCSI_RW6(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.readWrite.rw6 field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_RW6);

    //! \fn bool get_Hack_SCSI_RW6(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.readWrite.rw6 field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_RW6);

    //! \fn void set_Hack_SCSI_RW10(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.readWrite.rw10 field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_RW10);

    //! \fn bool get_Hack_SCSI_RW10(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.readWrite.rw10 field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_RW10);

    //! \fn void set_Hack_SCSI_RW12(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.readWrite.rw12 field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_RW12);

    //! \fn bool get_Hack_SCSI_RW12(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.readWrite.rw12 field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_RW12);

    //! \fn void set_Hack_SCSI_RW16(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.readWrite.rw16 field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_RW16);

    //! \fn bool get_Hack_SCSI_RW16(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.readWrite.rw16 field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_RW16);

    //! \fn void set_Hack_SCSI_No_VPD_Pages(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.noVPDPages field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_No_VPD_Pages);

    //! \fn bool get_Hack_SCSI_No_VPD_Pages(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.noVPDPages field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_No_VPD_Pages);

    //! \fn void set_Hack_SCSI_No_Mode_Pages(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.noModePages field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_No_Mode_Pages);

    //! \fn bool get_Hack_SCSI_No_Mode_Pages(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.noModePages field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_No_Mode_Pages);

    //! \fn void set_Hack_SCSI_No_Log_Pages(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.noLogPages field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_No_Log_Pages);

    //! \fn bool get_Hack_SCSI_No_Log_Pages(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.noLogPages field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_No_Log_Pages);

    //! \fn void set_Hack_SCSI_No_Log_Sub_Pages(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.noLogSubPages field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_No_Log_Sub_Pages);

    //! \fn bool get_Hack_SCSI_No_Log_Sub_Pages(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.noLogSubPages field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_No_Log_Sub_Pages);

    //! \fn void set_Hack_SCSI_Mode6_Bytes(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.mode6bytes field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_Mode6_Bytes);

    //! \fn bool get_Hack_SCSI_Mode6_Bytes(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.mode6bytes field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_Mode6_Bytes);

    //! \fn void set_Hack_SCSI_No_Mode_Sub_Pages(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.noModeSubPages field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_No_Mode_Sub_Pages);

    //! \fn bool get_Hack_SCSI_No_Mode_Sub_Pages(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.noModeSubPages field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_No_Mode_Sub_Pages);

    //! \fn void set_Hack_SCSI_No_Report_Supported_Ops(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.noReportSupportedOperations field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_No_Report_Supported_Ops);

    //! \fn bool get_Hack_SCSI_No_Report_Supported_Ops(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.noReportSupportedOperations field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_No_Report_Supported_Ops);

    //! \fn void set_Hack_SCSI_Report_Single_Op_Codes(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.reportSingleOpCodes field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_Report_Single_Op_Codes);

    //! \fn bool get_Hack_SCSI_Report_Single_Op_Codes(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.reportSingleOpCodes field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_Report_Single_Op_Codes);

    //! \fn void set_Hack_SCSI_Report_All_Op_Codes(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.reportAllOpCodes field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_Report_All_Op_Codes);

    //! \fn bool get_Hack_SCSI_Report_All_Op_Codes(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.reportAllOpCodes field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_Report_All_Op_Codes);

    //! \fn void set_Hack_SCSI_Security_Protocol_Supported(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.securityProtocolSupported field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_Security_Protocol_Supported);

    //! \fn bool get_Hack_SCSI_Security_Protocol_Supported(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.securityProtocolSupported field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_Security_Protocol_Supported);

    //! \fn void set_Hack_SCSI_Security_Protocol_Inc512(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.securityProtocolWithInc512 field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_Security_Protocol_Inc512);

    //! \fn bool get_Hack_SCSI_Security_Protocol_Inc512(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.securityProtocolWithInc512 field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_Security_Protocol_Inc512);

    //! \fn void set_Hack_SCSI_Pre_SCSI2_Inq_Data(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.preSCSI2InqData field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_Pre_SCSI2_Inq_Data);

    //! \fn bool get_Hack_SCSI_Pre_SCSI2_Inq_Data(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.preSCSI2InqData field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_Pre_SCSI2_Inq_Data);

    //! \fn void set_Hack_SCSI_INQ_ProductID_Offset(tDevice* M_NONNULL device, const uint8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.scsiInq.productIDOffset field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_U8_SETTER(set_Hack_SCSI_INQ_ProductID_Offset);

    //! \fn uint8_t get_Hack_SCSI_INQ_ProductID_Offset(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.scsiInq.productIDOffset field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_U8_GETTER(get_Hack_SCSI_INQ_ProductID_Offset);

    //! \fn void set_Hack_SCSI_INQ_ProductID_Length(tDevice* M_NONNULL device, const uint8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.scsiInq.productIDLength field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_U8_SETTER(set_Hack_SCSI_INQ_ProductID_Length);

    //! \fn uint8_t get_Hack_SCSI_INQ_ProductID_Length(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.scsiInq.productIDLength field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_U8_GETTER(get_Hack_SCSI_INQ_ProductID_Length);

    //! \fn void set_Hack_SCSI_INQ_ProductRev_Offset(tDevice* M_NONNULL device, const uint8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.scsiInq.productRevOffset field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_U8_SETTER(set_Hack_SCSI_INQ_ProductRev_Offset);

    //! \fn uint8_t get_Hack_SCSI_INQ_ProductRev_Offset(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.scsiInq.productRevOffset field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_U8_GETTER(get_Hack_SCSI_INQ_ProductRev_Offset);

    //! \fn void set_Hack_SCSI_INQ_ProductRev_Length(tDevice* M_NONNULL device, const uint8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.scsiInq.productRevLength field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_U8_SETTER(set_Hack_SCSI_INQ_ProductRev_Length);

    //! \fn uint8_t get_Hack_SCSI_INQ_ProductRev_Length(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.scsiInq.productRevLength field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_U8_GETTER(get_Hack_SCSI_INQ_ProductRev_Length);

    //! \fn void set_Hack_SCSI_INQ_VendorID_Offset(tDevice* M_NONNULL device, const uint8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.scsiInq.vendorIDOffset field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_U8_SETTER(set_Hack_SCSI_INQ_VendorID_Offset);

    //! \fn uint8_t get_Hack_SCSI_INQ_VendorID_Offset(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.scsiInq.vendorIDOffset field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_U8_GETTER(get_Hack_SCSI_INQ_VendorID_Offset);

    //! \fn void set_Hack_SCSI_INQ_VendorID_Length(tDevice* M_NONNULL device, const uint8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.scsiInq.vendorIDLength field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_U8_SETTER(set_Hack_SCSI_INQ_VendorID_Length);

    //! \fn uint8_t get_Hack_SCSI_INQ_VendorID_Length(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.scsiInq.vendorIDLength field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_U8_GETTER(get_Hack_SCSI_INQ_VendorID_Length);

    //! \fn void set_Hack_SCSI_INQ_SerialNumber_Offset(tDevice* M_NONNULL device, const uint8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.scsiInq.serialNumberOffset field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_U8_SETTER(set_Hack_SCSI_INQ_SerialNumber_Offset);

    //! \fn uint8_t get_Hack_SCSI_INQ_SerialNumber_Offset(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.scsiInq.serialNumberOffset field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_U8_GETTER(get_Hack_SCSI_INQ_SerialNumber_Offset);

    //! \fn void set_Hack_SCSI_INQ_SerialNumber_Length(tDevice* M_NONNULL device, const uint8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.scsiInq.serialNumberLength field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_U8_SETTER(set_Hack_SCSI_INQ_SerialNumber_Length);

    //! \fn uint8_t get_Hack_SCSI_INQ_SerialNumber_Length(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.scsiInq.serialNumberLength field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_U8_GETTER(get_Hack_SCSI_INQ_SerialNumber_Length);

    //! \fn void set_Hack_SCSI_WriteBuffer_No_Deferred_Download(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.writeBufferNoDeferredDownload field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_WriteBuffer_No_Deferred_Download);

    //! \fn bool get_Hack_SCSI_WriteBuffer_No_Deferred_Download(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.writeBufferNoDeferredDownload field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_WriteBuffer_No_Deferred_Download);

    //! \fn void set_Hack_SCSI_Mode6B_For_Subpage_Zero(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.useMode6BForSubpageZero field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_Mode6B_For_Subpage_Zero);

    //! \fn bool get_Hack_SCSI_Mode6B_For_Subpage_Zero(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.useMode6BForSubpageZero field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_Mode6B_For_Subpage_Zero);

    //! \fn void set_Hack_SCSI_Read_Buffer_Cmd_Size(tDevice* M_NONNULL device, const int8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.readBufferCmdSize field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_I8_SETTER(set_Hack_SCSI_Read_Buffer_Cmd_Size);

    //! \fn int8_t get_Hack_SCSI_Read_Buffer_Cmd_Size(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.readBufferCmdSize field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_I8_GETTER(get_Hack_SCSI_Read_Buffer_Cmd_Size);

    //! \fn void set_Hack_SCSI_No_SAT_VPD_Page(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.noSATVPDPage field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_No_SAT_VPD_Page);

    //! \fn bool get_Hack_SCSI_No_SAT_VPD_Page(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.noSATVPDPage field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_No_SAT_VPD_Page);

    //! \fn void set_Hack_SCSI_Sync_Cache_Mode(tDevice* M_NONNULL device, const eSCSI_Sync_Cache_Mode val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.syncCacheMode field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_ENUM_SETTER(set_Hack_SCSI_Sync_Cache_Mode, eSCSI_Sync_Cache_Mode);

    //! \fn eSCSI_Sync_Cache_Mode get_Hack_SCSI_Sync_Cache_Mode(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.syncCacheMode field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_ENUM_GETTER(get_Hack_SCSI_Sync_Cache_Mode, eSCSI_Sync_Cache_Mode);

    //! \fn void set_Hack_SCSI_Read_Capacity_Mode(tDevice* M_NONNULL device, const eSCSI_Read_Capacity_Mode val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.readCapacityMode field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_ENUM_SETTER(set_Hack_SCSI_Read_Capacity_Mode, eSCSI_Read_Capacity_Mode);

    //! \fn eSCSI_Read_Capacity_Mode get_Hack_SCSI_Read_Capacity_Mode(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.readCapacityMode field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_ENUM_GETTER(get_Hack_SCSI_Read_Capacity_Mode, eSCSI_Read_Capacity_Mode);

    //! \fn void set_Hack_SCSI_FUA_Mode(tDevice* M_NONNULL device, const eSCSI_FUA_Mode val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.fuaMode field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_ENUM_SETTER(set_Hack_SCSI_FUA_Mode, eSCSI_FUA_Mode);

    //! \fn eSCSI_FUA_Mode get_Hack_SCSI_FUA_Mode(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.fuaMode field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_ENUM_GETTER(get_Hack_SCSI_FUA_Mode, eSCSI_FUA_Mode);

    //! \fn void set_Hack_SCSI_Read_Capacity_Off_By_One(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.readCapacityOffByOne field; assigns both provenance flags from source.
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_Read_Capacity_Off_By_One);

    //! \fn bool get_Hack_SCSI_Read_Capacity_Off_By_One(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.readCapacityOffByOne field.
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_Read_Capacity_Off_By_One);

    //! \fn void set_Hack_SCSI_RBC_Capacity_Pad_12(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.rbcCapacityPad12 field; assigns both provenance flags from source.
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_RBC_Capacity_Pad_12);

    //! \fn bool get_Hack_SCSI_RBC_Capacity_Pad_12(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.rbcCapacityPad12 field.
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_RBC_Capacity_Pad_12);

    //! \fn void set_Hack_SCSI_Report_Luns_Mode(tDevice* M_NONNULL device, const eSCSI_Report_Luns_Mode val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.reportLunsMode field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_ENUM_SETTER(set_Hack_SCSI_Report_Luns_Mode, eSCSI_Report_Luns_Mode);

    //! \fn eSCSI_Report_Luns_Mode get_Hack_SCSI_Report_Luns_Mode(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.reportLunsMode field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_ENUM_GETTER(get_Hack_SCSI_Report_Luns_Mode, eSCSI_Report_Luns_Mode);

    //! \fn void set_Hack_SCSI_Write_And_Verify_Cmd_Size(tDevice* M_NONNULL device, const int8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.writeAndVerifyCmdSize field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_I8_SETTER(set_Hack_SCSI_Write_And_Verify_Cmd_Size);

    //! \fn int8_t get_Hack_SCSI_Write_And_Verify_Cmd_Size(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.writeAndVerifyCmdSize field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_I8_GETTER(get_Hack_SCSI_Write_And_Verify_Cmd_Size);

    //! \fn void set_Hack_SCSI_Write_Buffer_Cmd_Size(tDevice* M_NONNULL device, const int8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.writeBufferCmdSize field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_I8_SETTER(set_Hack_SCSI_Write_Buffer_Cmd_Size);

    //! \fn int8_t get_Hack_SCSI_Write_Buffer_Cmd_Size(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.writeBufferCmdSize field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_I8_GETTER(get_Hack_SCSI_Write_Buffer_Cmd_Size);

    //! \fn void set_Hack_SCSI_Write_Same_Cmd_Size(tDevice* M_NONNULL device, const int8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.writeSameCmdSize field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_I8_SETTER(set_Hack_SCSI_Write_Same_Cmd_Size);

    //! \fn int8_t get_Hack_SCSI_Write_Same_Cmd_Size(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.writeSameCmdSize field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_I8_GETTER(get_Hack_SCSI_Write_Same_Cmd_Size);

    //! \fn void set_Hack_SCSI_Write_Same_Data_Out_Required(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.writeSameDataOutRequired field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_Write_Same_Data_Out_Required);

    //! \fn bool get_Hack_SCSI_Write_Same_Data_Out_Required(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.writeSameDataOutRequired field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_Write_Same_Data_Out_Required);

    //! \fn void set_Hack_SCSI_No_Compare_Logical_Blocks(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.noCompareLogicalBlocks field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_No_Compare_Logical_Blocks);

    //! \fn bool get_Hack_SCSI_No_Compare_Logical_Blocks(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.noCompareLogicalBlocks field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_No_Compare_Logical_Blocks);

    //! \fn void set_Hack_SCSI_CmdDT_Checked(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.cmdDTchecked field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_CmdDT_Checked);

    //! \fn bool get_Hack_SCSI_CmdDT_Checked(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.cmdDTchecked field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_CmdDT_Checked);

    //! \fn void set_Hack_SCSI_CmdDT_Supported(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.scsiHacks.cmdDTSupported field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_SCSI_CmdDT_Supported);

    //! \fn bool get_Hack_SCSI_CmdDT_Supported(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.scsiHacks.cmdDTSupported field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_SCSI_CmdDT_Supported);

    // SCSI probe counters (passThroughHacks.scsiHacks): the increment/decrement wrappers
    // clamp the value internally so the raw field can never overflow or underflow. The
    // return value reports whether the counter actually changed (false at the clamp limit),
    // which leaves room for future clamp-triggered hack decisions without an API change.
    // The attempt counters are only ever read in >= MAX_*_ATTEMPTS comparisons, so clamping
    // them at those values keeps every read site behaving exactly as before.

    //! \fn bool increment_Hack_SCSI_MP6_SP0_Success(tDevice* M_NONNULL device)
    //! \brief Increments the passThroughHacks.scsiHacks.mp6sp0Success counter, clamped at UINT8_MAX.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was incremented, false when already at the clamp limit
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_MP6_SP0_Success(tDevice* M_NONNULL device);

    //! \fn bool decrement_Hack_SCSI_MP6_SP0_Success(tDevice* M_NONNULL device)
    //! \brief Decrements the passThroughHacks.scsiHacks.mp6sp0Success counter, clamped at 0.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was decremented, false when already at 0
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_MP6_SP0_Success(tDevice* M_NONNULL device);

    //! \fn bool increment_Hack_SCSI_Attempted_MP6s(tDevice* M_NONNULL device)
    //! \brief Increments the passThroughHacks.scsiHacks.attemptedMP6s counter, clamped at MAX_MP6_ATTEMPTS.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was incremented, false when already at the clamp limit
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Attempted_MP6s(tDevice* M_NONNULL device);

    //! \fn bool decrement_Hack_SCSI_Attempted_MP6s(tDevice* M_NONNULL device)
    //! \brief Decrements the passThroughHacks.scsiHacks.attemptedMP6s counter, clamped at 0.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was decremented, false when already at 0
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Attempted_MP6s(tDevice* M_NONNULL device);

    //! \fn bool increment_Hack_SCSI_Successful_MP6s(tDevice* M_NONNULL device)
    //! \brief Increments the passThroughHacks.scsiHacks.successfulMP6s counter, clamped at UINT8_MAX.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was incremented, false when already at the clamp limit
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Successful_MP6s(tDevice* M_NONNULL device);

    //! \fn bool decrement_Hack_SCSI_Successful_MP6s(tDevice* M_NONNULL device)
    //! \brief Decrements the passThroughHacks.scsiHacks.successfulMP6s counter, clamped at 0.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was decremented, false when already at 0
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Successful_MP6s(tDevice* M_NONNULL device);

    //! \fn bool increment_Hack_SCSI_Attempted_MP10s(tDevice* M_NONNULL device)
    //! \brief Increments the passThroughHacks.scsiHacks.attemptedMP10s counter, clamped at MAX_MP10_ATTEMPTS.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was incremented, false when already at the clamp limit
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Attempted_MP10s(tDevice* M_NONNULL device);

    //! \fn bool decrement_Hack_SCSI_Attempted_MP10s(tDevice* M_NONNULL device)
    //! \brief Decrements the passThroughHacks.scsiHacks.attemptedMP10s counter, clamped at 0.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was decremented, false when already at 0
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Attempted_MP10s(tDevice* M_NONNULL device);

    //! \fn bool increment_Hack_SCSI_Successful_MP10s(tDevice* M_NONNULL device)
    //! \brief Increments the passThroughHacks.scsiHacks.successfulMP10s counter, clamped at UINT8_MAX.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was incremented, false when already at the clamp limit
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Successful_MP10s(tDevice* M_NONNULL device);

    //! \fn bool decrement_Hack_SCSI_Successful_MP10s(tDevice* M_NONNULL device)
    //! \brief Decrements the passThroughHacks.scsiHacks.successfulMP10s counter, clamped at 0.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was decremented, false when already at 0
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Successful_MP10s(tDevice* M_NONNULL device);

    //! \fn bool increment_Hack_SCSI_Attempted_LPs(tDevice* M_NONNULL device)
    //! \brief Increments the passThroughHacks.scsiHacks.attemptedLPs counter, clamped at MAX_LP_ATTEMPTS.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was incremented, false when already at the clamp limit
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Attempted_LPs(tDevice* M_NONNULL device);

    //! \fn bool decrement_Hack_SCSI_Attempted_LPs(tDevice* M_NONNULL device)
    //! \brief Decrements the passThroughHacks.scsiHacks.attemptedLPs counter, clamped at 0.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was decremented, false when already at 0
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Attempted_LPs(tDevice* M_NONNULL device);

    //! \fn bool increment_Hack_SCSI_Successful_LPs(tDevice* M_NONNULL device)
    //! \brief Increments the passThroughHacks.scsiHacks.successfulLPs counter, clamped at UINT8_MAX.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was incremented, false when already at the clamp limit
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Successful_LPs(tDevice* M_NONNULL device);

    //! \fn bool decrement_Hack_SCSI_Successful_LPs(tDevice* M_NONNULL device)
    //! \brief Decrements the passThroughHacks.scsiHacks.successfulLPs counter, clamped at 0.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was decremented, false when already at 0
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Successful_LPs(tDevice* M_NONNULL device);

    //! \fn bool increment_Hack_SCSI_Attempted_VPDs(tDevice* M_NONNULL device)
    //! \brief Increments the passThroughHacks.scsiHacks.attemptedVPDs counter, clamped at MAX_VPD_ATTEMPTS.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was incremented, false when already at the clamp limit
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Attempted_VPDs(tDevice* M_NONNULL device);

    //! \fn bool decrement_Hack_SCSI_Attempted_VPDs(tDevice* M_NONNULL device)
    //! \brief Decrements the passThroughHacks.scsiHacks.attemptedVPDs counter, clamped at 0.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was decremented, false when already at 0
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Attempted_VPDs(tDevice* M_NONNULL device);

    //! \fn bool increment_Hack_SCSI_Successful_VPDs(tDevice* M_NONNULL device)
    //! \brief Increments the passThroughHacks.scsiHacks.successfulVPDs counter, clamped at UINT8_MAX.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was incremented, false when already at the clamp limit
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Successful_VPDs(tDevice* M_NONNULL device);

    //! \fn bool decrement_Hack_SCSI_Successful_VPDs(tDevice* M_NONNULL device)
    //! \brief Decrements the passThroughHacks.scsiHacks.successfulVPDs counter, clamped at 0.
    //! \param device pointer to the tDevice to update
    //! \returns true if the counter was decremented, false when already at 0
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Successful_VPDs(tDevice* M_NONNULL device);

    //! \fn void set_Hack_ATA_Max_Xfer_Length(tDevice* M_NONNULL device, const uint32_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.maxTransferLength field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_U32_SETTER(set_Hack_ATA_Max_Xfer_Length);

    //! \fn uint32_t get_Hack_ATA_Max_Xfer_Length(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.maxTransferLength field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_U32_GETTER(get_Hack_ATA_Max_Xfer_Length);

    //! \fn void set_Hack_ATA_SCT_Smart_Logs_Only(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.smartCommandTransportWithSMARTLogCommandsOnly field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_SCT_Smart_Logs_Only);

    //! \fn bool get_Hack_ATA_SCT_Smart_Logs_Only(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.smartCommandTransportWithSMARTLogCommandsOnly field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_SCT_Smart_Logs_Only);

    //! \fn void set_Hack_ATA_A1_Never_Supported(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.a1NeverSupported field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_A1_Never_Supported);

    //! \fn bool get_Hack_ATA_A1_Never_Supported(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.a1NeverSupported field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_A1_Never_Supported);

    //! \fn void set_Hack_ATA_A1_Ext_Command_When_Possible(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.a1ExtCommandWhenPossible field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_A1_Ext_Command_When_Possible);

    //! \fn bool get_Hack_ATA_A1_Ext_Command_When_Possible(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.a1ExtCommandWhenPossible field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_A1_Ext_Command_When_Possible);

    //! \fn void set_Hack_ATA_Return_Response_Info_Supported(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.returnResponseInfoSupported field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Return_Response_Info_Supported);

    //! \fn bool get_Hack_ATA_Return_Response_Info_Supported(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.returnResponseInfoSupported field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Return_Response_Info_Supported);

    //! \fn void set_Hack_ATA_Return_Response_Info_Needs_TDIR(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.returnResponseInfoNeedsTDIR field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Return_Response_Info_Needs_TDIR);

    //! \fn bool get_Hack_ATA_Return_Response_Info_Needs_TDIR(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.returnResponseInfoNeedsTDIR field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Return_Response_Info_Needs_TDIR);

    //! \fn void set_Hack_ATA_Return_Response_Ignore_Extend_Bit(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.returnResponseIgnoreExtendBit field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Return_Response_Ignore_Extend_Bit);

    //! \fn bool get_Hack_ATA_Return_Response_Ignore_Extend_Bit(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.returnResponseIgnoreExtendBit field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Return_Response_Ignore_Extend_Bit);

    //! \fn void set_Hack_ATA_Always_Use_TPSIU_For_SAT_Passthrough(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.alwaysUseTPSIUForSATPassthrough field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Always_Use_TPSIU_For_SAT_Passthrough);

    //! \fn bool get_Hack_ATA_Always_Use_TPSIU_For_SAT_Passthrough(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.alwaysUseTPSIUForSATPassthrough field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Always_Use_TPSIU_For_SAT_Passthrough);

    //! \fn void set_Hack_ATA_Always_Check_Condition_Available(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.alwaysCheckConditionAvailable field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Always_Check_Condition_Available);

    //! \fn bool get_Hack_ATA_Always_Check_Condition_Available(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.alwaysCheckConditionAvailable field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Always_Check_Condition_Available);

    //! \fn void set_Hack_ATA_DMA_Mode_Selection(tDevice* M_NONNULL device, const eATA_DMA_Selection val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.dmaModeSelection field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_ENUM_SETTER(set_Hack_ATA_DMA_Mode_Selection, eATA_DMA_Selection);

    //! \fn eATA_DMA_Selection get_Hack_ATA_DMA_Mode_Selection(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.dmaModeSelection field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_ENUM_GETTER(get_Hack_ATA_DMA_Mode_Selection, eATA_DMA_Selection);

    //! \fn void set_Hack_ATA_DMA_Not_Supported(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.dmaNotSupported field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_DMA_Not_Supported);

    //! \fn bool get_Hack_ATA_DMA_Not_Supported(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.dmaNotSupported field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_DMA_Not_Supported);

    //! \fn void set_Hack_ATA_Partial_RTFRs(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.partialRTFRs field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Partial_RTFRs);

    //! \fn bool get_Hack_ATA_Partial_RTFRs(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.partialRTFRs field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Partial_RTFRs);

    //! \fn void set_Hack_ATA_No_RTFRs_Possible(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.noRTFRsPossible field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_No_RTFRs_Possible);

    //! \fn bool get_Hack_ATA_No_RTFRs_Possible(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.noRTFRsPossible field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_No_RTFRs_Possible);

    //! \fn void set_Hack_ATA_Multi_Sector_PIO_With_Multiple_Mode(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.multiSectorPIOWithMultipleMode field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Multi_Sector_PIO_With_Multiple_Mode);

    //! \fn bool get_Hack_ATA_Multi_Sector_PIO_With_Multiple_Mode(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.multiSectorPIOWithMultipleMode field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Multi_Sector_PIO_With_Multiple_Mode);

    //! \fn void set_Hack_ATA_Single_Sector_PIO_Only(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.singleSectorPIOOnly field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Single_Sector_PIO_Only);

    //! \fn bool get_Hack_ATA_Single_Sector_PIO_Only(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.singleSectorPIOOnly field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Single_Sector_PIO_Only);

    //! \fn void set_Hack_ATA_28_Bit_Only(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.ata28BitOnly field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_28_Bit_Only);

    //! \fn bool get_Hack_ATA_28_Bit_Only(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.ata28BitOnly field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_28_Bit_Only);

    //! \fn void set_Hack_ATA_No_Multiple_Mode_Commands(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.noMultipleModeCommands field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_No_Multiple_Mode_Commands);

    //! \fn bool get_Hack_ATA_No_Multiple_Mode_Commands(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.noMultipleModeCommands field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_No_Multiple_Mode_Commands);

    //! \fn void set_Hack_ATA_Limited_Use_TPSIU(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.limitedUseTPSIU field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Limited_Use_TPSIU);

    //! \fn bool get_Hack_ATA_Limited_Use_TPSIU(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.limitedUseTPSIU field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Limited_Use_TPSIU);

    //! \fn void set_Hack_ATA_Disable_Check_Condition(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.disableCheckCondition field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Disable_Check_Condition);

    //! \fn bool get_Hack_ATA_Disable_Check_Condition(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.disableCheckCondition field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Disable_Check_Condition);

    //! \fn void set_Hack_ATA_Check_Condition_Empty(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.checkConditionEmpty field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Check_Condition_Empty);

    //! \fn bool get_Hack_ATA_Check_Condition_Empty(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.checkConditionEmpty field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Check_Condition_Empty);

    //! \fn void set_Hack_ATA_Possibly_Emulated_NVMe(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.possilbyEmulatedNVMe field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Possibly_Emulated_NVMe);

    //! \fn bool get_Hack_ATA_Possibly_Emulated_NVMe(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.possilbyEmulatedNVMe field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Possibly_Emulated_NVMe);

    //! \fn void set_Hack_ATA_Known_Realtek_USB(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.knownRealtekUSB field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Known_Realtek_USB);

    //! \fn bool get_Hack_ATA_Known_Realtek_USB(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.knownRealtekUSB field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Known_Realtek_USB);

    //! \fn void set_Hack_ATA_SMART_Enabled(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.smartEnabled field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_SMART_Enabled);

    //! \fn bool get_Hack_ATA_SMART_Enabled(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.smartEnabled field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_SMART_Enabled);

    //! \fn void set_Hack_ATA_Retry_Passthrough_Type(tDevice* M_NONNULL device, const eRetryPTType val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.retryPassthroughType field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_ENUM_SETTER(set_Hack_ATA_Retry_Passthrough_Type, eRetryPTType);

    //! \fn eRetryPTType get_Hack_ATA_Retry_Passthrough_Type(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.retryPassthroughType field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_ENUM_GETTER(get_Hack_ATA_Retry_Passthrough_Type, eRetryPTType);

    //! \fn void set_Hack_ATA_JM_PT_Dev_Set(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.jmPTDevSet field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_JM_PT_Dev_Set);

    //! \fn bool get_Hack_ATA_JM_PT_Dev_Set(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.jmPTDevSet field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_JM_PT_Dev_Set);

    //! \fn void set_Hack_ATA_Non_Data_Count_Broken(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.nonDataCountBroken field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Non_Data_Count_Broken);

    //! \fn bool get_Hack_ATA_Non_Data_Count_Broken(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.nonDataCountBroken field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Non_Data_Count_Broken);

    //! \fn void set_Hack_ATA_Non_Data_LBA_Broken(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.nonDataLBABroken field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Non_Data_LBA_Broken);

    //! \fn bool get_Hack_ATA_Non_Data_LBA_Broken(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.nonDataLBABroken field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Non_Data_LBA_Broken);

    //! \fn void set_Hack_ATA_Fixed_Sense_Hack(tDevice* M_NONNULL device, const eSATFixedFormatSenseHack val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.fixedSenseHack field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_ENUM_SETTER(set_Hack_ATA_Fixed_Sense_Hack, eSATFixedFormatSenseHack);

    //! \fn eSATFixedFormatSenseHack get_Hack_ATA_Fixed_Sense_Hack(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.fixedSenseHack field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_ENUM_GETTER(get_Hack_ATA_Fixed_Sense_Hack, eSATFixedFormatSenseHack);

    //! \fn void set_Hack_ATA_Fixed_Sense_Format(tDevice* M_NONNULL device, const eSAT_Fixed_Sense_Format val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.fixedSenseFormat field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_ENUM_SETTER(set_Hack_ATA_Fixed_Sense_Format, eSAT_Fixed_Sense_Format);

    //! \fn eSAT_Fixed_Sense_Format get_Hack_ATA_Fixed_Sense_Format(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.fixedSenseFormat field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_ENUM_GETTER(get_Hack_ATA_Fixed_Sense_Format, eSAT_Fixed_Sense_Format);

    //! \fn void set_Hack_ATA_Ident_And_Smart_Only(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.identAndSmartOnly field; assigns both provenance flags from source.
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_ATA_Ident_And_Smart_Only);

    //! \fn bool get_Hack_ATA_Ident_And_Smart_Only(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.identAndSmartOnly field.
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_ATA_Ident_And_Smart_Only);

    //! \fn void set_Hack_ATA_SAT_Port_Protocol_Override(tDevice* M_NONNULL device, const uint8_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.ataPTHacks.satPortProtocolOverride field; assigns both provenance flags from source.
    TDEV_ACCESSOR_U8_SETTER(set_Hack_ATA_SAT_Port_Protocol_Override);

    //! \fn uint8_t get_Hack_ATA_SAT_Port_Protocol_Override(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.ataPTHacks.satPortProtocolOverride field (0 = no override).
    TDEV_ACCESSOR_U8_GETTER(get_Hack_ATA_SAT_Port_Protocol_Override);

    //! \fn void set_Hack_NVMe_Max_Xfer_Length(tDevice* M_NONNULL device, const uint32_t val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.maxTransferLength field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_U32_SETTER(set_Hack_NVMe_Max_Xfer_Length);

    //! \fn uint32_t get_Hack_NVMe_Max_Xfer_Length(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.maxTransferLength field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_U32_GETTER(get_Hack_NVMe_Max_Xfer_Length);

    //! \fn void set_Hack_NVMe_Limited_Passthrough_Capabilities(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedPassthroughCapabilities field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Passthrough_Capabilities);

    //! \fn bool get_Hack_NVMe_Limited_Passthrough_Capabilities(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedPassthroughCapabilities field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Passthrough_Capabilities);

    //! \fn void set_Hack_NVMe_Limited_ID_Gen(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.identifyGeneric field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_ID_Gen);

    //! \fn bool get_Hack_NVMe_Limited_ID_Gen(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.identifyGeneric field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_ID_Gen);

    //! \fn void set_Hack_NVMe_Limited_ID_Controller(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.identifyController field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_ID_Controller);

    //! \fn bool get_Hack_NVMe_Limited_ID_Controller(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.identifyController field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_ID_Controller);

    //! \fn void set_Hack_NVMe_Limited_ID_Namespace(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.identifyNamespace field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_ID_Namespace);

    //! \fn bool get_Hack_NVMe_Limited_ID_Namespace(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.identifyNamespace field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_ID_Namespace);

    //! \fn void set_Hack_NVMe_Limited_Get_Log_Page(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.getLogPage field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Get_Log_Page);

    //! \fn bool get_Hack_NVMe_Limited_Get_Log_Page(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.getLogPage field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Get_Log_Page);

    //! \fn void set_Hack_NVMe_Limited_Format(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.format field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Format);

    //! \fn bool get_Hack_NVMe_Limited_Format(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.format field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Format);

    //! \fn void set_Hack_NVMe_Limited_Get_Features(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.getFeatures field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Get_Features);

    //! \fn bool get_Hack_NVMe_Limited_Get_Features(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.getFeatures field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Get_Features);

    //! \fn void set_Hack_NVMe_Limited_Firmware_Download(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.firmwareDownload field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Firmware_Download);

    //! \fn bool get_Hack_NVMe_Limited_Firmware_Download(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.firmwareDownload field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Firmware_Download);

    //! \fn void set_Hack_NVMe_Limited_Firmware_Commit(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.firmwareCommit field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Firmware_Commit);

    //! \fn bool get_Hack_NVMe_Limited_Firmware_Commit(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.firmwareCommit field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Firmware_Commit);

    //! \fn void set_Hack_NVMe_Limited_Vendor_Unique(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.vendorUnique field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Vendor_Unique);

    //! \fn bool get_Hack_NVMe_Limited_Vendor_Unique(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.vendorUnique field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Vendor_Unique);

    //! \fn void set_Hack_NVMe_Limited_Device_Self_Test(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.deviceSelfTest field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Device_Self_Test);

    //! \fn bool get_Hack_NVMe_Limited_Device_Self_Test(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.deviceSelfTest field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Device_Self_Test);

    //! \fn void set_Hack_NVMe_Limited_Sanitize(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.sanitize field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Sanitize);

    //! \fn bool get_Hack_NVMe_Limited_Sanitize(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.sanitize field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Sanitize);

    //! \fn void set_Hack_NVMe_Limited_NS_Management(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.namespaceManagement field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_NS_Management);

    //! \fn bool get_Hack_NVMe_Limited_NS_Management(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.namespaceManagement field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_NS_Management);

    //! \fn void set_Hack_NVMe_Limited_NS_Attachment(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.namespaceAttachment field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_NS_Attachment);

    //! \fn bool get_Hack_NVMe_Limited_NS_Attachment(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.namespaceAttachment field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_NS_Attachment);

    //! \fn void set_Hack_NVMe_Limited_Set_Features(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.setFeatures field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Set_Features);

    //! \fn bool get_Hack_NVMe_Limited_Set_Features(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.setFeatures field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Set_Features);

    //! \fn void set_Hack_NVMe_Limited_MI_Send(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.miSend field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_MI_Send);

    //! \fn bool get_Hack_NVMe_Limited_MI_Send(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.miSend field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_MI_Send);

    //! \fn void set_Hack_NVMe_Limited_MI_Receive(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.miReceive field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_MI_Receive);

    //! \fn bool get_Hack_NVMe_Limited_MI_Receive(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.miReceive field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_MI_Receive);

    //! \fn void set_Hack_NVMe_Limited_Security_Send(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.securitySend field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Security_Send);

    //! \fn bool get_Hack_NVMe_Limited_Security_Send(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.securitySend field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Security_Send);

    //! \fn void set_Hack_NVMe_Limited_Security_Receive(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.securityReceive field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Security_Receive);

    //! \fn bool get_Hack_NVMe_Limited_Security_Receive(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.securityReceive field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Security_Receive);

    //! \fn void set_Hack_NVMe_Limited_Format_User_Erase(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.formatUserSecureErase field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Format_User_Erase);

    //! \fn bool get_Hack_NVMe_Limited_Format_User_Erase(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.formatUserSecureErase field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Format_User_Erase);

    //! \fn void set_Hack_NVMe_Limited_Format_Crypto_Erase(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.formatCryptoSecureErase field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Format_Crypto_Erase);

    //! \fn bool get_Hack_NVMe_Limited_Format_Crypto_Erase(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.formatCryptoSecureErase field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Format_Crypto_Erase);

    //! \fn void set_Hack_NVMe_Limited_Sanitize_Crypto(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.sanitizeCrypto field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Sanitize_Crypto);

    //! \fn bool get_Hack_NVMe_Limited_Sanitize_Crypto(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.sanitizeCrypto field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Sanitize_Crypto);

    //! \fn void set_Hack_NVMe_Limited_Sanitize_Block(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.sanitizeBlock field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Sanitize_Block);

    //! \fn bool get_Hack_NVMe_Limited_Sanitize_Block(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.sanitizeBlock field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Sanitize_Block);

    //! \fn void set_Hack_NVMe_Limited_Sanitize_Overwrite(tDevice* M_NONNULL device, const bool val, const ePassthroughHackSource source)
    //! \brief Sets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.sanitizeOverwrite field of the tDevice passThroughHacks structure; assigns both provenance flags from source.
    //! \param device pointer to the tDevice to update
    //! \param val value to store
    //! \param source provenance of how this hack value was determined (ePassthroughHackSource)
    TDEV_ACCESSOR_BOOL_SETTER(set_Hack_NVMe_Limited_Sanitize_Overwrite);

    //! \fn bool get_Hack_NVMe_Limited_Sanitize_Overwrite(const tDevice* M_NONNULL device)
    //! \brief Gets the passThroughHacks.nvmePTHacks.limitedCommandsSupported.sanitizeOverwrite field of the tDevice passThroughHacks structure.
    //! \param device pointer to the tDevice to read
    //! \returns the current value of the field
    TDEV_ACCESSOR_BOOL_GETTER(get_Hack_NVMe_Limited_Sanitize_Overwrite);

    #undef TDEV_ACCESSOR_BOOL_SETTER
    #undef TDEV_ACCESSOR_BOOL_GETTER
    #undef TDEV_ACCESSOR_U32_SETTER
    #undef TDEV_ACCESSOR_U32_GETTER
    #undef TDEV_ACCESSOR_I8_SETTER
    #undef TDEV_ACCESSOR_I8_GETTER
    #undef TDEV_ACCESSOR_U8_SETTER
    #undef TDEV_ACCESSOR_U8_GETTER
    #undef TDEV_ACCESSOR_ENUM_SETTER
    #undef TDEV_ACCESSOR_ENUM_GETTER
    // Set the output stream for verbose output for a given device.
    // This must be opened with write permissions as fprintf and fputs will be used to write to it.
    M_PARAM_RW(1)
    M_PARAM_RW(2)
    OPENSEA_TRANSPORT_API eReturnValues set_tDevice_Verbose_Output_Stream(tDevice* M_NONNULL device,
                                                                          FILE* M_NONNULL    stream);

    // Set the output stream for a verbose output for a given device. This version takes a file descriptor value
    // (integer) and will use fdopen to internally convret to FILE*. This must be opened with write permission. This
    // must be opened with write permissions as fprintf and fputs will be used to write to it.
    M_PARAM_RW(1)
    M_PARAM_RO(3)
    M_FILE_DESCRIPTOR_W(2)
    OPENSEA_TRANSPORT_API eReturnValues set_tDevice_Verbose_Output_File_Descriptor(tDevice* M_NONNULL    device,
                                                                                   int                   fd,
                                                                                   const char* M_NONNULL mode);

    M_PARAM_RO(1)
    M_PARAM_RO(3)
    M_NULL_TERM_STRING(3)
    OPENSEA_TRANSPORT_API int print_tDevice_Verbose_String(const tDevice* M_NONNULL device,
                                                           eVerbosityLevels         verboseLevel,
                                                           const char* M_NONNULL    string);

    M_PARAM_RO(1)
    M_PARAM_RO(3)
    FUNC_ATTR_PRINTF(3, 4)
    OPENSEA_TRANSPORT_API int print_tDevice_Verbose_Formatted_String(const tDevice* M_NONNULL device,
                                                                     eVerbosityLevels         verboseLevel,
                                                                     const char* M_NONNULL    format,
                                                                     ...);

    M_PARAM_RO(1)
    M_PARAM_RO(3)
    FUNC_ATTR_PRINTF(3, 0)
    OPENSEA_TRANSPORT_API int vprint_tDevice_Verbose_Formatted_String(const tDevice* M_NONNULL device,
                                                                      eVerbosityLevels         verboseLevel,
                                                                      const char* M_NONNULL    format,
                                                                      va_list                  args);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API void print_Command_Time_Verbose(const tDevice* M_NONNULL device,
                                                          eVerbosityLevels         verbosity,
                                                          uint64_t                 timeInNanoSeconds);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API void print_Time_Verbose(const tDevice* M_NONNULL device,
                                                  eVerbosityLevels         verbosity,
                                                  uint64_t                 timeInNanoSeconds);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API int flush_tDevice_Verbose_Stream(const tDevice* M_NONNULL device);

    M_PARAM_RO(1)
    M_PARAM_RO(2)
    M_NULL_TERM_STRING(2)
    OPENSEA_TRANSPORT_API int print_tDevice_Return_Enum(const tDevice* M_NONNULL device,
                                                        const char* M_NONNULL    message,
                                                        eReturnValues            ret);

    M_PARAM_RO(1)
    M_PARAM_RO_SIZE(3, 4)
    OPENSEA_TRANSPORT_API int print_tDevice_Data_Buffer(const tDevice* M_NONNULL device,
                                                        eVerbosityLevels         verboseLevel,
                                                        const uint8_t* M_NONNULL buffer,
                                                        uint32_t                 bufferLen,
                                                        bool                     showPrintableASCII);

    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_PARAM_RO(3)
    M_NULL_TERM_STRING(2)
    M_NULL_TERM_STRING(3)
    static M_INLINE void set_Device_Name_In_tDevice(tDevice* M_NONNULL     device,
                                                    const char* M_NONNULL  name,
                                                    const char* M_NULLABLE friendlyName)
    {
        if (device != M_NULLPTR && name != M_NULLPTR)
        {
            M_IGNORE_SAFE_ERRNO_CALL(
                safe_strncpy(device->os_info.name, sizeof(device->os_info.name), name, OS_HANDLE_NAME_MAX_LENGTH),
                "This should always fit within this buffer.");
            if (friendlyName != M_NULLPTR)
            {
                M_IGNORE_SAFE_ERRNO_CALL(safe_strncpy(device->os_info.friendlyName,
                                                      sizeof(device->os_info.friendlyName), friendlyName,
                                                      OS_HANDLE_FRIENDLY_NAME_MAX_LENGTH),
                                         "This should always fit within this buffer.");
            }
        }
    }

    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_PARAM_RO(3)
    M_NULL_TERM_STRING(2)
    M_NULL_TERM_STRING(3)
    static M_INLINE void set_Second_Device_Name_In_tDevice(tDevice* M_NONNULL     device,
                                                           const char* M_NONNULL  name,
                                                           const char* M_NULLABLE friendlyName)
    {
        if (device != M_NULLPTR && name != M_NULLPTR)
        {
#if defined(__linux__) || defined(__sun)
            M_IGNORE_SAFE_ERRNO_CALL(safe_strncpy(device->os_info.secondName, sizeof(device->os_info.secondName), name,
                                                  OS_SECOND_HANDLE_NAME_LENGTH),
                                     "This should always fit within this buffer.");
            if (friendlyName != M_NULLPTR)
            {
                M_IGNORE_SAFE_ERRNO_CALL(safe_strncpy(device->os_info.secondFriendlyName,
                                                      sizeof(device->os_info.secondFriendlyName), friendlyName,
                                                      OS_SECOND_HANDLE_NAME_LENGTH),
                                         "This should always fit within this buffer.");
            }
#else
        M_USE_UNUSED(friendlyName);
#endif
            // TODO: Make second handles available for all systems since this can come in handy  and make everything
            // easier to manage.
        }
    }

    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_PARAM_RO(3)
    M_NULL_TERM_STRING(2)
    M_NULL_TERM_STRING(3)
    static M_INLINE void set_Third_Device_Name_In_tDevice(tDevice* M_NONNULL     device,
                                                          const char* M_NONNULL  name,
                                                          const char* M_NULLABLE friendlyName)
    {
        if (device != M_NULLPTR && name != M_NULLPTR)
        {
#if defined(__linux__) && !defined(VMK_CROSS_COMP)
            M_IGNORE_SAFE_ERRNO_CALL(safe_strncpy(device->os_info.thirdName, sizeof(device->os_info.thirdName), name,
                                                  OS_THIRD_HANDLE_NAME_LENGTH),
                                     "This should always fit within this buffer.");
            if (friendlyName != M_NULLPTR)
            {
                M_IGNORE_SAFE_ERRNO_CALL(safe_strncpy(device->os_info.thirdFriendlyName,
                                                      sizeof(device->os_info.thirdFriendlyName), friendlyName,
                                                      OS_THIRD_HANDLE_NAME_LENGTH),
                                         "This should always fit within this buffer.");
            }
#else
        M_USE_UNUSED(friendlyName);
#endif
            // TODO: Make second handles available for all systems since this can come in handy  and make everything
            // easier to manage.
        }
    }

    M_PARAM_RW(1)
    M_PARAM_RO(2)
    static M_INLINE void copy_ata_identify_to_tdevice(tDevice* M_NONNULL device,
                                                      const uint8_t      identifyData[M_NONNULL_ARRAY 512])
    {

        if (device != M_NULLPTR && M_REINTERPRET_CAST(uintptr_t, &device->drive_info.IdentifyData.ata) !=
                                       M_REINTERPRET_CAST(uintptr_t, identifyData))
        {
            M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(M_REINTERPRET_CAST(void*, &device->drive_info.IdentifyData.ata),
                                                 sizeof(device->drive_info.IdentifyData.ata), identifyData, 512),
                                     "Destination and source for identify data are equivalent at 512B");
        }
    }

    M_PARAM_RW(1)
    M_PARAM_RO(2)
    static M_INLINE void copy_NVMe_Controller_Identify_To_tDevice(tDevice* M_NONNULL device,
                                                                  const uint8_t      identifyData[M_NONNULL_ARRAY 4096])
    {
        if (device != M_NULLPTR && M_REINTERPRET_CAST(uintptr_t, &device->drive_info.IdentifyData.nvme.ctrl) !=
                                       M_REINTERPRET_CAST(uintptr_t, identifyData))
        {
            M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(M_REINTERPRET_CAST(void*, &device->drive_info.IdentifyData.nvme.ctrl),
                                                 sizeof(device->drive_info.IdentifyData.nvme.ctrl), identifyData, 4096),
                                     "Destination and source for identify data are equivalent at 4096B");
        }
    }

    M_PARAM_RW(1)
    M_PARAM_RO(2)
    static M_INLINE void copy_NVMe_Namespace_Identify_To_tDevice(tDevice* M_NONNULL device,
                                                                 const uint8_t      identifyData[M_NONNULL_ARRAY 4096])
    {
        if (device != M_NULLPTR && M_REINTERPRET_CAST(uintptr_t, &device->drive_info.IdentifyData.nvme.ns) !=
                                       M_REINTERPRET_CAST(uintptr_t, identifyData))
        {
            M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(M_REINTERPRET_CAST(void*, &device->drive_info.IdentifyData.nvme.ns),
                                                 sizeof(device->drive_info.IdentifyData.nvme.ns), identifyData, 4096),
                                     "Destination and source for identify data are equivalent at 4096B");
        }
    }

    M_PARAM_RW(1)
    static M_INLINE void set_Device_Last_Error(tDevice* M_NONNULL device, lasterror_t error)
    {
        if (device != M_NULLPTR)
        {
            device->os_info.last_error = error;
        }
    }

    M_PARAM_RW(1)
    M_PARAM_RO_SIZE(2, 3)
    M_NONNULL_IF_NONZERO_SIZE(2, 3)
    static M_INLINE void copy_Last_Command_Sense_Data_To_tDevice(tDevice* M_NONNULL        device,
                                                                 const uint8_t* M_NULLABLE sense,
                                                                 uint32_t                  senseDataLength)
    {
        if (device != M_NULLPTR && sense != M_NULLPTR &&
            M_REINTERPRET_CAST(uintptr_t, device->drive_info.lastCommandSenseData) !=
                M_REINTERPRET_CAST(uintptr_t, sense))
        {
            uint32_t copyLength = senseDataLength < SPC3_SENSE_LEN ? senseDataLength : SPC3_SENSE_LEN;
            if (senseDataLength > 0)
            {
                M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(device->drive_info.lastCommandSenseData,
                                                     sizeof(device->drive_info.lastCommandSenseData), sense,
                                                     copyLength),
                                         "Copying sense data to tDevice should always fit!");
            }
            if (copyLength < sizeof(device->drive_info.lastCommandSenseData))
            {
                // memset remaining bytes
                M_IGNORE_SAFE_ERRNO_CALL(safe_memset(device->drive_info.lastCommandSenseData + copyLength,
                                                     sizeof(device->drive_info.lastCommandSenseData) - copyLength, 0,
                                                     sizeof(device->drive_info.lastCommandSenseData) - copyLength),
                                         "Clearing remaining sense data in tDevice should always pass!");
            }
        }
    }

    M_PARAM_RW(1)
    static M_INLINE void clear_Last_Command_Sense_Data_In_tDevice(tDevice* M_NONNULL device)
    {
        if (device != M_NULLPTR)
        {
            M_IGNORE_SAFE_ERRNO_CALL(safe_memset(device->drive_info.lastCommandSenseData,
                                                 sizeof(device->drive_info.lastCommandSenseData), 0,
                                                 sizeof(device->drive_info.lastCommandSenseData)),
                                     "Clearing last command sense data in tDevice should always pass!");
        }
    }

    M_PARAM_RW(1)
    static M_INLINE void copy_Last_Command_ATA_Sense_Data_To_tDevice(tDevice* M_NONNULL device,
                                                                     bool               valid,
                                                                     uint8_t            senseKey,
                                                                     uint8_t            asc,
                                                                     uint8_t            ascq)
    {
        if (device != M_NULLPTR)
        {
            if (valid)
            {
                device->drive_info.ataSenseData.validData                    = true;
                device->drive_info.ataSenseData.senseKey                     = senseKey;
                device->drive_info.ataSenseData.additionalSenseCode          = asc;
                device->drive_info.ataSenseData.additionalSenseCodeQualifier = ascq;
            }
            else
            {
                device->drive_info.ataSenseData.validData                    = false;
                device->drive_info.ataSenseData.senseKey                     = 0;
                device->drive_info.ataSenseData.additionalSenseCode          = 0;
                device->drive_info.ataSenseData.additionalSenseCodeQualifier = 0;
            }
        }
    }

    M_PARAM_RW(1)
    M_PARAM_RO(2)
    static M_INLINE void copy_Last_Command_RTFRs_To_tDevice(tDevice* M_NONNULL             device,
                                                            const ataReturnTFRs* M_NONNULL lastCommandRTFRs)
    {
        if (device != M_NULLPTR && lastCommandRTFRs != M_NULLPTR)
        {
            M_IGNORE_SAFE_ERRNO_CALL(
                safe_memcpy(&device->drive_info.lastCommandRTFRs, sizeof(device->drive_info.lastCommandRTFRs),
                            lastCommandRTFRs, sizeof(ataReturnTFRs)),
                "Destination and source for RTFRs is the same and has the same size. This should always pass!");
        }
    }

    M_PARAM_RW(1)
    static M_INLINE void copy_Last_NVMe_Command_Result_To_tDevice(tDevice* M_NONNULL device, uint32_t dw0, uint32_t dw3)
    {
        if (device != M_NULLPTR)
        {
            device->drive_info.lastNVMeResult.lastNVMeCommandSpecific = dw0;
            device->drive_info.lastNVMeResult.lastNVMeStatus          = dw3;
        }
    }

    M_PARAM_RW(1)
    static M_INLINE void set_Last_Command_Time_To_tDevice(tDevice* M_NONNULL device, uint64_t timeInNanoseconds)
    {
        if (device != M_NULLPTR)
        {
            device->drive_info.lastCommandTimeNanoSeconds = timeInNanoseconds;
        }
    }

    M_PARAM_RO(1)
    static M_INLINE uint64_t get_Last_Command_Time_From_tDevice(const tDevice* M_NONNULL device)
    {
        if (device != M_NULLPTR)
        {
            return device->drive_info.lastCommandTimeNanoSeconds;
        }
        return 0;
    }

    // Common enum for getting/setting power states.
    // This enum encompasses Mode Sense/Select commands for SCSI, Set Features for ATA
    // And Get/Set Features for NVMe. Lower layers must translated bits according to interface.
    typedef enum eFeatureModeSelectEnum
    {
        CURRENT_VALUE,
        CHANGEABLE_VALUE,
        DEFAULT_VALUE,
        SAVED_VALUE,
        CAPABILITIES
    } eFeatureModeSelect;

    // this enum is used to know which power conditions we are interested in...it is here so that both ATA and SCSI can
    // see it
    typedef enum ePowerConditionIDEnum
    {
        PWR_CND_NOT_SET   = -1,
        PWR_CND_STANDBY_Z = 0x00, // value according to ATA spec.
        PWR_CND_STANDBY_Y = 0x01, // value according to ATA spec.
        PWR_CND_IDLE_A    = 0x81, // value according to ATA spec.
        PWR_CND_IDLE_B    = 0x82, // value according to ATA spec.
        PWR_CND_IDLE_C    = 0x83, // value according to ATA spec.
        PWR_CND_ALL       = 0xFF, // value according to ATA spec.
        PWR_CND_ACTIVE, // Not defined in ATA, but another power mode that may be specified, so it is placed after the
                        // defined ATA values.
        PWR_CND_IDLE,   // Legacy idle mode. Basically the same as idle_a, but defined separately since a different
                        // command may be used to transition to this mode.
        PWR_CND_IDLE_UNLOAD, // sending the idle immediate - unload option
        PWR_CND_STANDBY,     // Legacy Standby mode. Basically the same as standby_z, but defined separately since a
                             // different command may be used to transition to this mode.
        PWR_CND_SLEEP, // Sleep mode. WARNING: This require a reset to wake up from, but it is included here for those
                       // that want to do this
        PWR_CND_RESERVED
    } ePowerConditionID;

#define LEGACY_DRIVE_SEC_SIZE UINT16_C(512)
#define COMMON_4K_SIZE        UINT16_C(4096)
#define MAX_28_BIT_LBA        UINT32_C(0xFFFFFFF)
#define MAX_48_BIT_LBA        UINT64_C(0xFFFFFFFFFFFF)

    // the following link can be used to look-up and add additional OUIs
    // https://standards.ieee.org/develop/regauth/oui/public.html
    typedef enum eIEEE_OUIsEnum
    {
        IEEE_UNKNOWN             = 0,
        IEEE_MAXTOR              = 0x0010B9,
        IEEE_SEAGATE_SAMSUNG_HDD = 0x0004CF, // appears to be what Seagate Samsung drives have for OUI
        IEEE_SEAGATE_NVME        = 0x0004CF,
        IEEE_SEAGATE1            = 0x000C50,
        IEEE_SEAGATE2            = 0x0011C6,
        IEEE_SEAGATE3            = 0x0014C3,
        IEEE_SEAGATE4            = 0x001862,
        IEEE_SEAGATE5            = 0x001D38,
        IEEE_SEAGATE6            = 0x002037,
        IEEE_SEAGATE7            = 0x0024B6,
        IEEE_SEAGATE8            = 0xB45253,
        IEEE_SAMSUNG_SSD         = 0x002538,
        IEEE_SAMSUNG_HDD1        = 0x0000F0,
        IEEE_SAMSUNG_HDD2        = 0x0024E9,
        IEEE_VENDOR_A            = 0x00242F,
        IEEE_VENDOR_A_TECHNOLOGY = 0x00A075,
    } eIEEE_OUIs;

    // http://www.linux-usb.org/usb.ids
    typedef enum eUSBVendorIDsEnum
    {
        USB_Vendor_Unknown                            = 0,
        USB_Vendor_SunplusIT                          = 0x1BCF,
        USB_Vendor_Adaptec                            = 0x03F3,
        USB_Vendor_Buffalo                            = 0x0411,
        USB_Vendor_TI                                 = 0x0451,
        USB_Vendor_Logitec_Inc                        = 0x046D,
        USB_Vendor_Seagate                            = 0x0477,
        USB_Vendor_Integrated_Techonology_Express_Inc = 0x048D,
        USB_Vendor_Cypress                            = 0x04B4,
        USB_Vendor_IO_DATA                            = 0x04BB,
        USB_Vendor_Samsung                            = 0x04E8,
        USB_Vendor_Sunplus                            = 0x04FC,
        USB_Vendor_Alcor_Micro_Corp                   = 0x058F,
        USB_Vendor_LaCie                              = 0x059F,
        USB_Vendor_GenesysLogic                       = 0x05E3,
        USB_Vendor_Prolific                           = 0x067B,
        USB_Vendor_SanDisk_Corp                       = 0x0781,
        USB_Vendor_Logitec_Corp                       = 0x0789,
        USB_Vendor_Silicon_Motion                     = 0x090C,
        USB_Vendor_Oxford                             = 0x0928,
        USB_Vendor_Seagate_RSS                        = 0x0BC2,
        USB_Vendor_Realtek                            = 0x0BDA,
        USB_Vendor_Maxtor                             = 0x0D49,
        USB_Vendor_Phison                             = 0x0D7D,
        USB_Vendor_Initio                             = 0x13FD,
        USB_Vendor_Kingston = 0x13FE, // Some online databases show patriot memory, and one also shows Phison. Most
                                      // recognize this as Kingston.
        USB_Vendor_JMicron  = 0x152D,
        USB_Vendor_ASMedia  = 0x174C,
        USB_Vendor_4G_Systems_GmbH  = 0x1955,
        USB_Vendor_SeagateBranded   = 0x1A2A,
        USB_Vendor_Symwave          = 0x1CA1,
        USB_Vendor_ChipsBank        = 0x1E3D,
        USB_Vendor_Via_Labs         = 0x2109,
        USB_Vendor_Dell             = 0x413C,
        USB_Vendor_Kingston_Generic = 0x8888,
        // Add new enumerations above this line!
        USB_Vendor_MaxValue = 0xFFFF
    } eUSBVendorIDs;

    typedef enum e1394OUIsEnum // a.k.a. vendor IDs
    {
        IEEE1394_Vendor_Unknown = 0,
        // IEEE1394_Vendor_Maxtor  = 0x001075,//This is a second Maxtor VID, but it is not listed as used, which is why
        // it is commented out
        IEEE1394_Vendor_Maxtor  = 0x0010B9,
        IEEE1394_Vendor_Seagate = 0x002037,
        IEEE1394_Vendor_Quantum = 0x00E09E,
        // Add new enumerations above this line!
        IEEE1394_Vendor_MaxValue =
            0xFFFFFF // this should be the the highest possible value for an IEEE OUI as they are 24bits in size.
    } e1394OUIs;     // a.k.a. vendor IDs

    // There are multiple resources that can be used to find these:
    // https://pcisig.com/membership/member-companies?combine=&order=field_vendor_id&sort=asc
    // https://www.pcilookup.com/
    // https://pci-ids.ucw.cz/
    // Not used at this time, but have added IDs that have been found in use for HBAs
    typedef enum ePCIVendorIDsEnum
    {
        PCI_VENDOR_UNKNOWN       = 0,
        PCI_VENDOR_LSI           = 0x1000, // now broadcom
        PCI_VENDOR_IBM           = 0x1014,
        PCI_VENDOR_AMD           = 0x1022,
        PCI_VENDOR_HP            = 0x103C,
        PCI_VENDOR_SILICON_IMAGE = 0x1095,
        PCI_VENDOR_HIGHPOINT     = 0x1103,
        PCI_VENDOR_MICROCHIP     = 0x11F8, // or PMC?
        PCI_VENDOR_SEAGATE       = 0x1BB1,
        PCI_VENDOR_LACIE         = 0x1C19,
        PCI_VENDOR_3WARE         = 0x13C1,
        PCI_VENDOR_BROADCOM      = 0x14E4,
        PCI_VENDOR_HPE           = 0x1590,
        PCI_VENDOR_ARECA         = 0x17D3,
        PCI_VENDOR_JMICRON       = 0x197B,
        PCI_VENDOR_AVAGO         = 0x1A1F,
        PCI_VENDOR_RED_HAT       = 0x1AF4,
        PCI_VENDOR_ASMEDIA       = 0x1B21,
        PCI_VENDOR_MARVEL        = 0x1DCA,
        PCI_VENDOR_INTEL         = 0x8086,
        PCI_VENDOR_ADAPTEC       = 0x9004,
        PCI_VENDOR_ADAPTEC_2     = 0x9005,
    } ePCIVendorIDs;

#define SEAGATE_VENDOR_ID PCI_VENDOR_SEAGATE
#define LACIE_VENDOR_ID   PCI_VENDOR_LACIE

    typedef enum eSeagateFamilyEnum
    {
        NON_SEAGATE      = 0,
        SEAGATE          = BIT1,
        MAXTOR           = BIT2,
        SAMSUNG          = BIT3,
        LACIE            = BIT4,
        SEAGATE_VENDOR_A = BIT5,
        SEAGATE_VENDOR_B = BIT6,
        SEAGATE_VENDOR_C = BIT7,
        SEAGATE_VENDOR_D = BIT8,
        SEAGATE_VENDOR_E = BIT9,
        // Ancient history
        SEAGATE_QUANTUM          = BIT10, // Quantum Corp. Vendor ID QUANTUM (SCSI)
        SEAGATE_CDC              = BIT11, // Control Data Systems. Vendor ID CDC (SCSI)
        SEAGATE_CONNER           = BIT12, // Conner Peripherals. Vendor ID CONNER (SCSI)
        SEAGATE_MINISCRIBE       = BIT13, // MiniScribe. Vendor ID MINSCRIB (SCSI)
        SEAGATE_DEC              = BIT14, // Digital Equipment Corporation. Vendor ID DEC (SCSI)
        SEAGATE_PRARIETEK        = BIT15, // PrarieTek. Vendor ID PRAIRIE (SCSI).
        SEAGATE_PLUS_DEVELOPMENT = BIT16, // Plus Development. Unknown detection
        SEAGATE_CODATA           = BIT17, // CoData. Unknown detection
        // Recently Added
        SEAGATE_VENDOR_F      = BIT18,
        SEAGATE_VENDOR_G      = BIT19,
        SEAGATE_VENDOR_H      = BIT20,
        SEAGATE_VENDOR_SSD_PJ = BIT21, // Older enterprise NVMe drives that had some unique capabilities
        SEAGATE_VENDOR_K      = BIT22,
    } eSeagateFamily;

    // The scan flags should each be a bit in a 32bit unsigned integer.
    //  bits 0:7 Will be used for drive type selection.
    //  bits 8:15 will be used for interface selection. So this is slightly different because if you say SCSI interface
    //  you can get back both ATA and SCSI drives if they are connected to say a SAS card Linux - bit 16 will be used to
    //  change the handle that shows up from the scan. Linux - bit 17 will be used to show the SD to SG mapping in
    //  linux. Windows - bit 16 will be used to show the long device handle name RAID interfaces (including csmi) may
    //  use bits 31:26 (so far those are the only ones used by CSMI)

#define DEFAULT_SCAN          0
#define ALL_DRIVES            0xFF
#define ATA_DRIVES            BIT0
#define USB_DRIVES            BIT1
#define SCSI_DRIVES           BIT2
#define NVME_DRIVES           BIT3
#define RAID_DRIVES           BIT4
#define ALL_INTERFACES        0xFF00
#define IDE_INTERFACE_DRIVES  BIT8
#define SCSI_INTERFACE_DRIVES BIT9
#define USB_INTERFACE_DRIVES  BIT10
#define NVME_INTERFACE_DRIVES BIT11
#define RAID_INTERFACE_DRIVES BIT12
#define SD_HANDLES            BIT16 // this is a Linux specific flag to show SDX handles instead of SGX handles
#define SG_TO_SD              BIT17
// #define SAT_12_BYTE BIT18
#define SCAN_SEAGATE_ONLY BIT19
#define AGRESSIVE_SCAN                                                                                                 \
    BIT20 // this can wake a drive up because a bus rescan may be issued. (currently only implemented in Windows)
#if defined(ENABLE_CSMI)
#    define ALLOW_DUPLICATE_DEVICE                                                                                     \
        BIT24 // This is ONLY used by the scan_And_Print_Devs function to filter what is output from it. This does NOT
              // affect get_Device_List.
#    define IGNORE_CSMI                                                                                                \
        BIT25 // only works in Windows since Linux never adopted CSMI support. Set this to ignore CSMI devices, or
              // compile opensea-transport without the ENABLE_CSMI preprocessor definition.
#endif
#define SCAN_IRONWOLF_NAS_ONLY BIT26
#define SCAN_SKYHAWK_EXOS_ONLY BIT27

    typedef enum eZoneReportingOptionsEnum
    {
        ZONE_REPORT_LIST_ALL_ZONES                             = 0x00,
        ZONE_REPORT_LIST_EMPTY_ZONES                           = 0x01,
        ZONE_REPORT_LIST_IMPLICIT_OPEN_ZONES                   = 0x02,
        ZONE_REPORT_LIST_EXPLICIT_OPEN_ZONES                   = 0x03,
        ZONE_REPORT_LIST_CLOSED_ZONES                          = 0x04,
        ZONE_REPORT_LIST_FULL_ZONES                            = 0x05,
        ZONE_REPORT_LIST_READ_ONLY_ZONES                       = 0x06,
        ZONE_REPORT_LIST_OFFLINE_ZONES                         = 0x07,
        ZONE_REPORT_LIST_INACTIVE_ZONES                        = 0x08,
        ZONE_REPORT_LIST_ZONES_WITH_RESET_SET_TO_ONE           = 0x10,
        ZONE_REPORT_LIST_ZONES_WITH_NON_SEQ_SET_TO_ONE         = 0x11,
        ZONE_REPORT_LIST_ALL_ZONES_EXCEPT_GAP_ZONES            = 0x3E,
        ZONE_REPORT_LIST_ALL_ZONES_THAT_ARE_NOT_WRITE_POINTERS = 0x3F
    } eZoneReportingOptions;

    typedef enum eZoneDomainReportingOptionsEnum
    {
        ZONE_DOMAIN_REPORT_ALL_ZONE_DOMAINS            = 0x00,
        ZONE_DOMAIN_REPORT_ALL_ZONES_ACTIVE            = 0x01,
        ZONE_DOMAIN_REPORT_CONTAIN_ACTIVE_ZONES        = 0x02,
        ZONE_DOMAIN_REPORT_DO_NOT_CONTAIN_ACTIVE_ZONES = 0x03,
    } eZoneDomainReportingOptions;

    typedef enum eRealmsReportingOptionsEnum
    {
        REALMS_REPORT_ALL_REALMS                                                    = 0x00,
        REALMS_REPORT_ALL_REALMS_CONTAIN_SEQUENTIAL_OR_BEFORE_REQUIRED_ACTIVE_ZONES = 0x01,
        REALMS_REPORT_SEQUENTIAL_WRITE_REQUIRED_ACTIVE_ZONES                        = 0x02,
        REALMS_REPORT_SEQUENTIAL_WRITE_PREFERRED_ACTIVE_ZONES                       = 0x03,
    } eRealmsReportingOptions;

    typedef enum eZMActionEnum
    {
        ZM_ACTION_REPORT_ZONES         = 0x00, // dma in
        ZM_ACTION_CLOSE_ZONE           = 0x01, // non data-out
        ZM_ACTION_FINISH_ZONE          = 0x02, // non data-out
        ZM_ACTION_OPEN_ZONE            = 0x03, // non data-out
        ZM_ACTION_RESET_WRITE_POINTERS = 0x04, // non data-out
        ZM_ACTION_SEQUENTIALIZE_ZONE   = 0x05, // non data-out
        ZM_ACTION_REPORT_REALMS        = 0x06, // dma in
        ZM_ACTION_REPORT_ZONE_DOMAINS  = 0x07, // dma in
        ZM_ACTION_ZONE_ACTIVATE        = 0x08, // dma in
        ZM_ACTION_ZONE_QUERY           = 0x09, // dma in
    } eZMAction;

    OPENSEA_TRANSPORT_API bool os_Is_Infinite_Timeout_Supported(void);

// NOTE: This is only possible in some OS's! If you request this and it's not supported, OS_TIMEOUT_TOO_LARGE is
// returned.
#define INFINITE_TIMEOUT_VALUE UINT32_MAX

// Below, we have nastyness in order to figure out maximum possible timeouts (these may be less than infinite in case
// you need to know a time that is NOT infinite)
#if defined(UEFI_C_SOURCE)
#    define MAX_CMD_TIMEOUT_SECONDS UINT32_MAX
#elif defined(_WIN32)
#    define MAX_CMD_TIMEOUT_SECONDS 108000
#elif defined(__linux__)
#    define MAX_CMD_TIMEOUT_SECONDS 4294967
#elif defined(__FreeBSD__) || defined(__DragonFly__)
#    define MAX_CMD_TIMEOUT_SECONDS 4294967
#elif defined(__NetBSD__) || defined(__OpenBSD__)
#    define MAX_CMD_TIMEOUT_SECONDS INT_MAX
#elif defined(__sun)
#    define MAX_CMD_TIMEOUT_SECONDS 65535
#elif defined(_AIX)
#    define MAX_CMD_TIMEOUT_SECONDS                                                                                    \
        (UINT32_MAX - 1) /*NOTE: This may not be correct but the field that sets this is a uint32. Setting to 1 less   \
                            than infinite's current value -TJE*/
#elif defined(__hpux)
#    define MAX_CMD_TIMEOUT_SECONDS UINT_MAX
#else
#    error "Need to set MAX_CMD_TIMEOUT_SECONDS for this OS"
#endif

    //-----------------------------------------------------------------------------
    //
    //  get_Opensea_Transport_Version()
    //
    //! \brief   Description:  Get the API version. Alternative way is to
    //                          read OPENSEA_TRANSPORT_VERSION from version.h
    //
    //  Entry:
    //!   \param[out] ver = apiVersionInfo version block to be filled.
    //!
    //  Exit:
    //!   \return SUCCESS - pass, !SUCCESS fail or something went wrong
    //
    //-----------------------------------------------------------------------------
    M_PARAM_WO(1) OPENSEA_TRANSPORT_API eReturnValues get_Opensea_Transport_Version(apiVersionInfo* M_NONNULL ver);

    //-----------------------------------------------------------------------------
    //
    //  get_Version_Block()
    //
    //! \brief   Description:  Get the library device block version.
    //
    //  Entry:
    //!   \param[out] ver = versionBlock structure to be filled.
    //!
    //  Exit:
    //!   \return SUCCESS - pass, !SUCCESS fail or something went wrong
    //
    //-----------------------------------------------------------------------------
    M_PARAM_WO(1) OPENSEA_TRANSPORT_API eReturnValues get_Version_Block(versionBlock* M_NONNULL ver);

    OPENSEA_TRANSPORT_API bool validate_Device_Struct(versionBlock sanity);

#define DEFAULT_GET_DEV_FLAGS 0

    //-----------------------------------------------------------------------------
    //
    //  get_Opensea_Transport_Version_str()
    //
    //! \brief   Description:  Get the API version as string. Alternative way is to
    //                          read OPENSEA_TRANSPORT_VERSION from version.h
    //
    //  Entry:
    //!   \param[out] ver = dest_Version_str string to be filled in.
    //!
    //  Exit:
    //!   \return SUCCESS - dest_Version_str pointer or 0 if something went wrong
    //
    //-----------------------------------------------------------------------------
    OPENSEA_TRANSPORT_API char* M_NULLABLE get_Opensea_Transport_Version_str(char* M_NONNULL dest_Version_str,
                                                                             size_t          dest_len);

    //-----------------------------------------------------------------------------
    //
    //  get_Opensea_Transport_Version_str_len()
    //
    //! \brief   Description:  Get the API version string lenght needed from version.h
    //
    //  Entry:
    //!   \param[out] none
    //!
    //  Exit:
    //!   \return length of string needed to pass into get_Opensea_Transport_Version_str() including null terminator
    //
    //-----------------------------------------------------------------------------
    OPENSEA_TRANSPORT_API M_CONST_FUNC size_t get_Opensea_Transport_Version_str_len(void) M_UNSEQUENCED;

    //-----------------------------------------------------------------------------
    //
    //  get_Device()
    //
    //! \brief   Description:  Given a device name (e.g.\\PhysicalDrive0) returns the file descriptor.
    //!                        Function opens the device if everything goes well,
    //!                        it returns a file handle
    //
    //  Entry:
    //!   \param[in] filename = name of the device to open
    //!   \param[in] device = device struct to hold the handle among other information
    //!
    //  Exit:
    //!   \return SUCCESS - pass, !SUCCESS fail or something went wrong
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1)
    M_NULL_TERM_STRING(1)
    M_PARAM_RW(2)
    OPENSEA_TRANSPORT_API eReturnValues get_Device(const char* M_NONNULL filename, tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  get_Device_Count()
    //
    //! \brief   Description:  Get the count of devices in the system that this library
    //!                        can talk to. This function is used in conjunction with
    //!                        get_Device_List, so that enough memory is allocated.
    //
    //  Entry:
    //!   \param[out] numberOfDevices = integer to hold the number of devices found.
    //!   \param[in] flags = bit field based mask to let application control.
    //!                      NOTE: only csmi flags are used right now.
    //!
    //  Exit:
    //!   \return SUCCESS - pass, !SUCCESS fail or something went wrong
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API eReturnValues get_Device_Count(uint32_t* M_NONNULL numberOfDevices, uint64_t flags);

    //-----------------------------------------------------------------------------
    //
    //  get_Device_List()
    //
    //! \brief   Description:  Get a list of devices that the library supports.
    //!                        Use get_Device_Count to figure out how much memory is
    //!                        needed to be allocated for the device list. The memory
    //!                        allocated must be the multiple of device structure.
    //!                        The application can pass in less memory than needed
    //!                        for all devices in the system, in which case the library
    //!                        will fill the provided memory with how ever many device
    //!                        structures it can hold.
    //  Entry:
    //!   \param[out] ptrToDeviceList = pointer to the allocated memory for the device list
    //!   \param[in]  sizeInBytes = size of the entire list in bytes.
    //!   \param[in]  ver = versionBlock structure filled in by application for
    //!                              sanity check by library.
    //!   \param[in] flags = bitfield based mask to let application control.
    //!                      NOTE: only csmi flags are used right now
    //!
    //  Exit:
    //!   \return SUCCESS - pass, WARN_NOT_ALL_DEVICES_ENUMERATED - some deviec had trouble being enumerated. Validate
    //!   that it's drive_type is not UNKNOWN_DRIVE, !SUCCESS fail or something went wrong
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API eReturnValues get_Device_List(tDevice* M_NONNULL const ptrToDeviceList,
                                                        uint32_t                 sizeInBytes,
                                                        versionBlock             ver,
                                                        uint64_t                 flags);

    //-----------------------------------------------------------------------------
    //
    //  close_Device()
    //
    //! \brief   Description:  Given a tDevice, close it's handle.
    //
    //  Entry:
    //!   \param[in] device = device struct that holds device information.
    //!
    //  Exit:
    //!   \return SUCCESS - pass, !SUCCESS fail or something went wrong
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RW(1) OPENSEA_TRANSPORT_API eReturnValues close_Device(tDevice* M_NONNULL device);

    // If this returns true, a timeout can be sent with INFINITE_TIMEOUT_VALUE definition and it will be issued,
    // otherwise you must try MAX_CMD_TIMEOUT_SECONDS instead
    OPENSEA_TRANSPORT_API bool os_Is_Infinite_Timeout_Supported(void);

    //-----------------------------------------------------------------------------
    //
    //  os_Device_Reset(const tDevice *device)
    //
    //! \brief   Description:  Attempts a device reset through OS functions available. NOTE: This won't work on every
    //! device
    //
    //  Entry:
    //!   \param[in]  device = pointer to device context!
    //!
    //!
    //  Exit:
    //!   \return SUCCESS = pass, OS_COMMAND_NOT_AVAILABLE = not support in this OS or driver of the device,
    //!   OS_COMMAND_BLOCKED = failed to perform the reset
    //
    //-----------------------------------------------------------------------------
    OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Device_Reset(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  os_Bus_Reset(const tDevice *device)
    //
    //! \brief   Description:  Attempts a bus reset through OS functions available. NOTE: This won't work on every
    //! device
    //
    //  Entry:
    //!   \param[in]  device = pointer to device context!
    //!
    //!
    //  Exit:
    //!   \return SUCCESS = pass, OS_COMMAND_NOT_AVAILABLE = not support in this OS or driver of the device,
    //!   OS_COMMAND_BLOCKED = failed to perform the reset
    //
    //-----------------------------------------------------------------------------
    OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Bus_Reset(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  os_Controller_Reset(const tDevice *device)
    //
    //! \brief   Description:  Attempts a controller reset through OS functions available. NOTE: This won't work on
    //! every device
    //
    //  Entry:
    //!   \param[in]  device = pointer to device context!
    //!
    //!
    //  Exit:
    //!   \return SUCCESS = pass, OS_COMMAND_NOT_AVAILABLE = not support in this OS or driver of the device,
    //!   OS_COMMAND_BLOCKED = failed to perform the reset
    //
    //-----------------------------------------------------------------------------
    OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Controller_Reset(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  os_Lock_Device(const tDevice *device)
    //
    //! \brief   Description:  Issues the FSCTL_LOCK_VOLUME ioctl on the open handle to prevent any interuptions during
    //! a command or sequence of commands.
    //!                        It is strongly recommended that the unlock is called after this is done to return the
    //!                        device to a "sharing" mode again.
    //
    //  Entry:
    //!   \param[in]  device = pointer to device context!
    //!
    //  Exit:
    //!   \return SUCCESS = pass, OS_COMMAND_NOT_AVAILABLE = not support in this OS or driver of the device,
    //!   OS_COMMAND_BLOCKED = failed to perform the reset
    //
    //-----------------------------------------------------------------------------
    OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Lock_Device(const tDevice* M_NONNULL device);

    OPENSEA_TRANSPORT_API M_PARAM_RW(1) eReturnValues os_Get_Exclusive(tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  os_Unlock_Device(const tDevice *device)
    //
    //! \brief   Description:  Issues the FSCTL_UNLOCK_VOLUME ioctl on the open handle to restore shared functionality
    //! on the device.
    //
    //  Entry:
    //!   \param[in]  device = pointer to device context!
    //!
    //  Exit:
    //!   \return SUCCESS = pass, OS_COMMAND_NOT_AVAILABLE = not support in this OS or driver of the device,
    //!   OS_COMMAND_BLOCKED = failed to perform the reset
    //
    //-----------------------------------------------------------------------------
    OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Unlock_Device(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  os_Unlock_Device(const tDevice *device)
    //
    //! \brief   Description:  Issues IOCTL_DISK_UPDATE_PROPERTIES to force an update of the known filesystem...or
    //! attempts to.
    //
    //  Entry:
    //!   \param[in]  device = pointer to device context!
    //!
    //  Exit:
    //!   \return SUCCESS = pass, NOT_SUPPORTED = IOCTL not available, or did not work. - TJE
    //
    //-----------------------------------------------------------------------------
    OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Update_File_System_Cache(const tDevice* M_NONNULL device);

    OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_nvme_Reset(const tDevice* M_NONNULL device);

    OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_nvme_Subsystem_Reset(const tDevice* M_NONNULL device);

    OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues
        os_Unmount_File_Systems_On_Device(const tDevice* M_NONNULL device);

    OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Erase_Boot_Sectors(const tDevice* M_NONNULL device);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API eReturnValues os_Disable_Idle_Power(const tDevice* M_NONNULL device);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API eReturnValues os_Restore_Idle_Power(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  scan_And_Print_Devs()
    //
    //! \brief   Description:  Scan for devices on the supported interfaces & print info.
    //!                        Function that scans for valid devices on all interfaces.
    //                         IMPORTANT: Try best to not send a command to the device.
    //
    //  Entry:
    //!   \param[in] flags = Flags for future use to control the scan
    //!   \param[in] scanVerbosity = the verbosity to run the scan at
    //!
    //  Exit:
    //
    //-----------------------------------------------------------------------------
    OPENSEA_TRANSPORT_API void scan_And_Print_Devs(unsigned int flags, eVerbosityLevels scanVerbosity);

    //-----------------------------------------------------------------------------
    //
    //  get_Device_Strings_For_Display()
    //
    //! \brief   Description:  Returns the model, serial number, and firmware revision strings to use for display.
    //!                        When a drive is behind a USB/SAT bridge, the standard drive info fields hold the bridge's
    //!                        SCSI identity while the actual drive's identity is stored in the bridge info (child
    //!                        MN/SN/FW). The child drive identity is preferred when it is available.
    //!
    //  Entry:
    //!   \param[in] device = the device to get the strings for
    //!   \param[out] modelString = pointer to a const char* to receive the model number string
    //!   \param[out] serialString = pointer to a const char* to receive the serial number string
    //!   \param[out] fwString = pointer to a const char* to receive the firmware revision string
    //!
    //  Exit:
    //!   \return void
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1)
    M_PARAM_RW(2)
    M_PARAM_RW(3)
    M_PARAM_RW(4)
    OPENSEA_TRANSPORT_API void get_Device_Strings_For_Display(const tDevice* M_NONNULL         device,
                                                              const char* M_NONNULL* M_NONNULL modelString,
                                                              const char* M_NONNULL* M_NONNULL serialString,
                                                              const char* M_NONNULL* M_NONNULL fwString);

#define SCAN_DISPLAY_HANDLE_STRING_LENGTH 256
    typedef struct s_scanDriveInfo
    {
        char displayHandle[SCAN_DISPLAY_HANDLE_STRING_LENGTH];
        char vendor[T10_VENDOR_ID_LEN + 1];
        char modelNumber[MODEL_NUM_LEN + 1]; // not INQ
        char serialNumber[SERIAL_NUM_LEN + 1];
        char firmwareVersion[FW_REV_LEN + 1];
    } scanDriveInfo;

    //-----------------------------------------------------------------------------
    //
    //  get_Devs_For_Scan_And_Print()
    //
    //! \brief   Description:  Scan for devices on the supported interfaces & print info.
    //!                        Function that scans for valid devices on all interfaces.
    //                         IMPORTANT: Try best to not send a command to the device.
    //
    //  Entry:
    //!   \param[in] flags = Flags for future use to control the scan
    //!   \param[in] scanVerbosity = the verbosity to run the scan at
    //!   \param[out] numberOfDevices = number of devices that needed to be displayed
    //!   \param[out] deviceList = list for the device information
    //
    //  Exit:
    //!   \return SUCCESS - pass, !SUCCESS fail or something went wrong
    //-----------------------------------------------------------------------------
    M_PARAM_RW(3)
    M_PARAM_RW(4)
    OPENSEA_TRANSPORT_API eReturnValues get_Devs_For_Scan_And_Print(unsigned int        flags,
                                                                    eVerbosityLevels    scanVerbosity,
                                                                    uint32_t* M_NONNULL numberOfDevices,
                                                                    scanDriveInfo * M_NONNULL * M_NULLABLE deviceList);

    //-----------------------------------------------------------------------------
    //
    //  load_Bin_Buf()
    //
    //! \brief   Description:  load contents of binary file to buffer
    //
    //  Entry:
    //!   \param[in] filename = name of file to be read from
    //!   \param[in] myBuf = the buffer to be filled
    //!   \param[in] bufSize = amount of data to be written
    //!
    //  Exit:
    //!   \return size_t bytes read
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1)
    M_NULL_TERM_STRING(1)
    M_PARAM_WO_SIZE(2, 3)
    OPENSEA_TRANSPORT_API size_t load_Bin_Buf(const char* M_NONNULL filename, void* M_NONNULL myBuf, size_t bufSize);

    //-----------------------------------------------------------------------------
    //
    //  scan_Drive_Type_Filter()
    //
    //! \brief   Description:  This is a filter function used by scan to determine which drives found we want to show
    //
    //  Entry:
    //!   \param[in] device - pointer to the device structure that has already been filled in by get_Device()
    //!   \param[in] scanFlags = flags used to control scan. All flags that don't pertain to drive type are ignored.
    //!
    //  Exit:
    //!   \return true = show drive, false = don't show drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) bool scan_Drive_Type_Filter(const tDevice* M_NONNULL device, uint32_t scanFlags);

    //-----------------------------------------------------------------------------
    //
    //  scan_Drive_Type_Filter()
    //
    //! \brief   Description:  This is a filter function used by scan to determine which drive interfaces found we want
    //! to show
    //
    //  Entry:
    //!   \param[in] device - pointer to the device structure that has already been filled in by get_Device()
    //!   \param[in] scanFlags = flags used to control scan. All flags that don't pertain to drive interface are
    //!   ignored.
    //!
    //  Exit:
    //!   \return true = show drive, false = don't show drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) bool scan_Interface_Type_Filter(const tDevice* M_NONNULL device, uint32_t scanFlags);

    //-----------------------------------------------------------------------------
    //
    //  is_Seagate_Family( tDevice* M_NONNULL device )
    //
    //! \brief   Checks if the device is a Seagate drive, a Samsung HDD drive, a Maxtor Drive, or a LaCie Drive. This
    //! should be used for features we want to allow only on Seagate Supported products (erase, etc).
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!
    //  Exit:
    //!   \return eSeagateFamily enum value. See enum for meanings
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API eSeagateFamily is_Seagate_Family(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  is_Seagate_MN(tDevice* M_NONNULL device )
    //
    //! \brief   Checks if the passed in model number string starts with ST which means it's a seagate MN
    //
    //  Entry:
    //!   \param[in]  string - the  model number string to check
    //!
    //  Exit:
    //!   \return 1 = It is a Seagate Drive, 0 - Not a Seagate Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) M_NULL_TERM_STRING(1) OPENSEA_TRANSPORT_API bool is_Seagate_MN(const char* M_NONNULL string);

    //-----------------------------------------------------------------------------
    //
    //  is_Seagate_VendorID( tDevice* M_NONNULL device )
    //
    //! \brief   Checks if the vendor ID for a device is Seagate or SEAGATE. Useful for determinging a SAS or USB drive
    //! is a seagate drive
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!
    //  Exit:
    //!   \return 1 = It is a Seagate Drive, 0 - Not a Seagate Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Seagate_VendorID(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  is_Seagate(tDevice* M_NONNULL device )
    //
    //! \brief   Checks if the device is a Seagate drive
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!   \param[in]  USBchildDrive - set to true to check USB child drive information. if set to false, this will
    //!   automatically also check the child drive info (this is really just used for recursion in the function)
    //!
    //  Exit:
    //!   \return 1 = It is a Seagate Drive, 0 - Not a Seagate Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Seagate(const tDevice* M_NONNULL device, bool USBchildDrive);

    M_PARAM_RW(1) OPENSEA_TRANSPORT_API void seagate_External_SN_Cleanup(char* M_NONNULL* M_NONNULL sn, size_t snlen);

    //-----------------------------------------------------------------------------
    //
    //  is_LaCie( tDevice* M_NONNULL device )
    //
    //! \brief   Checks if the device is a LaCie drive
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!
    //  Exit:
    //!   \return 1 = It is a LaCie Drive, 0 - Not a LaCie Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_LaCie(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  is_Samsung_String(tDevice* M_NONNULL device )
    //
    //! \brief   Checks if the passed in string (model number or vendor id) are SAMSUNG
    //
    //  Entry:
    //!   \param[in]  string - string to check for Samsung
    //!
    //  Exit:
    //!   \return 1 = It is a Samsung Drive, 0 - Not a Samsung Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) M_NULL_TERM_STRING(1) OPENSEA_TRANSPORT_API bool is_Samsung_String(const char* M_NONNULL string);

    //-----------------------------------------------------------------------------
    //
    //  is_Samsung_HDD( tDevice* M_NONNULL device )
    //
    //! \brief   Checks if the device is a Samsung HDD drive
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!   \param[in]  USBchildDrive - set to true to check USB child drive information. if set to false, this will
    //!   automatically also check the child drive info (this is really just used for recursion in the function)
    //!
    //  Exit:
    //!   \return 1 = It is a Samsung Drive, 0 - Not a Samsung Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Samsung_HDD(const tDevice* M_NONNULL device, bool USBchildDrive);

    //-----------------------------------------------------------------------------
    //
    //  is_Maxtor_String( tDevice* M_NONNULL device )
    //
    //! \brief   Checks if the passed in string (model number or vendor id) are MAXTOR
    //
    //  Entry:
    //!   \param[in]  string - string to check if it is a maxtor name
    //!
    //  Exit:
    //!   \return 1 = It is a Maxtor Drive, 0 - Not a Maxtor Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) M_NULL_TERM_STRING(1) OPENSEA_TRANSPORT_API bool is_Maxtor_String(const char* M_NONNULL string);

    //-----------------------------------------------------------------------------
    //
    //  is_Maxtor( tDevice* M_NONNULL device )
    //
    //! \brief   Checks if the device is a Maxtor drive
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!   \param[in]  USBchildDrive - set to true to check USB child drive information. if set to false, this will
    //!   automatically also check the child drive info (this is really just used for recursion in the function)
    //!
    //  Exit:
    //!   \return 1 = It is a Maxtor Drive, 0 - Not a Maxtor Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Maxtor(const tDevice* M_NONNULL device, bool USBchildDrive);

    //-----------------------------------------------------------------------------
    //
    //  is_Seagate_Model_Vendor_A( tDevice* M_NONNULL device )
    //
    //! \brief   Checks if the device is a Seagate partnership product
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!
    //  Exit:
    //!   \return 1 = It is a Seagate Partner Drive, 0 - Not a Seagate-Partner Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Seagate_Model_Vendor_A(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  is_Vendor_A(tDevice* M_NONNULL device )
    //
    //! \brief   Checks if the device is a Partner drive
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!   \param[in]  USBchildDrive - set to true to check USB child drive information. if set to false, this will
    //!   automatically also check the child drive info (this is really just used for recursion in the function)
    //!
    //  Exit:
    //!   \return 1 = It is a Partner Drive, 0 - Not a Partner Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Vendor_A(const tDevice* M_NONNULL device, bool USBchildDrive);

    M_PARAM_RO(1) M_NULL_TERM_STRING(1) OPENSEA_TRANSPORT_API bool is_Conner_Model_Number(const char* M_NONNULL mn);

    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Conner_VendorID(const tDevice* M_NONNULL device);

    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Connor(const tDevice* M_NONNULL device, bool USBchildDrive);

    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_CDC_VendorID(const tDevice* M_NONNULL device);

    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_DEC_VendorID(const tDevice* M_NONNULL device);

    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_MiniScribe_VendorID(const tDevice* M_NONNULL device);

    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Quantum_VendorID(const tDevice* M_NONNULL device);

    M_PARAM_RO(1)
    M_NULL_TERM_STRING(1) OPENSEA_TRANSPORT_API bool is_Quantum_Model_Number(const char* M_NONNULL string);

    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Quantum(const tDevice* M_NONNULL device, bool USBchildDrive);

    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_PrarieTek_VendorID(const tDevice* M_NONNULL device);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API bool is_Seagate_Model_Number_Vendor_B(const tDevice* M_NONNULL device, bool USBchildDrive);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API bool is_Seagate_Model_Number_Vendor_C(const tDevice* M_NONNULL device, bool USBchildDrive);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API bool is_Seagate_Model_Number_Vendor_D(const tDevice* M_NONNULL device, bool USBchildDrive);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API bool is_Seagate_Model_Number_Vendor_E(const tDevice* M_NONNULL device, bool USBchildDrive);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API bool is_Seagate_Model_Number_Vendor_SSD_PJ(const tDevice* M_NONNULL device,
                                                                     bool                     USBchildDrive);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API bool is_Seagate_Model_Number_Vendor_F(const tDevice* M_NONNULL device, bool USBchildDrive);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API bool is_Seagate_Model_Number_Vendor_G(const tDevice* M_NONNULL device, bool USBchildDrive);

    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API bool is_Seagate_Model_Number_Vendor_H(const tDevice* M_NONNULL device, bool USBchildDrive);

    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Seagate_Vendor_K(const tDevice* M_NONNULL device);

    typedef enum eIronwolf_NAS_DriveEnum
    {
        NON_IRONWOLF_NAS_DRIVE,
        IRONWOLF_NAS_DRIVE,
        IRONWOLF_PRO_NAS_DRIVE,
    } eIronwolf_NAS_Drive;

    //-----------------------------------------------------------------------------
    //
    //  is_Ironwolf_NAS_Drive(const tDevice *device, bool USBchildDrive)
    //
    //! \brief   Checks if the device is a Ironwolf or Ironwolf Pro NAS drive
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!   \param[in]  USBchildDrive - set to true to check USB child drive information. if set to false, this will
    //!   automatically also check the child drive info (this is really just used for recursion in the function)
    //!
    //  Exit:
    //!   \return 0 = Not a Ironwolf NAS Drive, 1 - a Ironwolf NAS Drive, 2 - a Ironwolf Pro NAS Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API eIronwolf_NAS_Drive is_Ironwolf_NAS_Drive(const tDevice* M_NONNULL device,
                                                                    bool                     USBchildDrive);

    typedef enum eFirecuda_DriveEnum
    {
        NON_FIRECUDA_DRIVE,
        FIRECUDA_DRIVE,
        FIRECUDA_X_DRIVE,
    } eFirecuda_Drive;

    //-----------------------------------------------------------------------------
    //
    //  is_Firecuda_Drive(const tDevice *device, bool USBchildDrive)
    //
    //! \brief   Checks if the device is a Firecuda drive
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!   \param[in]  USBchildDrive - set to true to check USB child drive information. if set to false, this will
    //!   automatically also check the child drive info (this is really just used for recursion in the function)
    //!
    //  Exit:
    //!   \return 1 = It is a Firecuda Drive, 2 = It is a FireCudaX Drive, 0 - Not a Firecuda Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API eFirecuda_Drive is_Firecuda_Drive(const tDevice* M_NONNULL device, bool USBchildDrive);

    typedef enum eSkyhawk_DriveEnum
    {
        NON_SKYHAWK_DRIVE,
        SKYHAWK_DRIVE,
        SKYHAWK_AI_DRIVE,
    } eSkyhawk_Drive;

    //-----------------------------------------------------------------------------
    //
    //  is_Skyhawk_Drive(const tDevice *device, bool USBchildDrive)
    //
    //! \brief   Checks if the device is a Skyhawk or Skyhawk AI drive
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!   \param[in]  USBchildDrive - set to true to check USB child drive information. if set to false, this will
    //!   automatically also check the child drive info (this is really just used for recursion in the function)
    //!
    //  Exit:
    //!   \return 0 = Not a Skyhawk Drive, 1 - a Skyhawk Drive, 2 - a Skyhawk AI Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API eSkyhawk_Drive is_Skyhawk_Drive(const tDevice* M_NONNULL device, bool USBchildDrive);

    //-----------------------------------------------------------------------------
    //
    //  is_Nytro_Drive(const tDevice *device, bool USBchildDrive)
    //
    //! \brief   Checks if the device is a Firecuda drive
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!   \param[in]  USBchildDrive - set to true to check USB child drive information. if set to false, this will
    //!   automatically also check the child drive info (this is really just used for recursion in the function)
    //!
    //  Exit:
    //!   \return 1 = It is a Nytro Drive, 0 - Not a Nytro Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Nytro_Drive(const tDevice* M_NONNULL device, bool USBchildDrive);

    //-----------------------------------------------------------------------------
    //
    //  is_Exos_Drive(const tDevice *device, bool USBchildDrive)
    //
    //! \brief   Checks if the device is a Firecuda drive
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!   \param[in]  USBchildDrive - set to true to check USB child drive information. if set to false, this will
    //!   automatically also check the child drive info (this is really just used for recursion in the function)
    //!
    //  Exit:
    //!   \return 1 = It is a Exos Drive, 0 - Not a Exos Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Exos_Drive(const tDevice* M_NONNULL device, bool USBchildDrive);

    //-----------------------------------------------------------------------------
    //
    //  is_Barracuda_Drive(const tDevice *device, bool USBchildDrive)
    //
    //! \brief   Checks if the device is a Firecuda drive
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!   \param[in]  USBchildDrive - set to true to check USB child drive information. if set to false, this will
    //!   automatically also check the child drive info (this is really just used for recursion in the function)
    //!
    //  Exit:
    //!   \return 1 = It is a Barracuda Drive, 0 - Not a Barracuda Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Barracuda_Drive(const tDevice* M_NONNULL device, bool USBchildDrive);

    //-----------------------------------------------------------------------------
    //
    //  is_SSD( tDevice* M_NONNULL device )
    //
    //! \brief   Checks if the device is an SSD or not. This just looks at the media type to see if it is MEDIA_SSD or
    //! MEDIA_NVM
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!
    //  Exit:
    //!   \return 1 = It is a SSD Drive, 0 - Not a SSD Drive
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_SSD(const tDevice* M_NONNULL device);

    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_SATA(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  is_Sector_Size_Emulation_Active( tDevice* M_NONNULL device )
    //
    //! \brief   Checks if sector size emulation is active. This is only really useful on SAT interfaces/drivers. This
    //! will always be false when the isValid bool is set to false in thebridge info struct
    //!          This will likely only be true for some USB devices greater than 2.2TB, but SAT spec allows SAT devices
    //!          to emulate different sector sizes (although any emulation is vendor specific to the SATL)
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!
    //  Exit:
    //!   \return true = sector size emulation is active, false = sector size emulation is inactive, i.e. SATL reported
    //!   block size = device reported block size
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Sector_Size_Emulation_Active(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  is_Blocksize_And_Capacity_In_Sync( tDevice* M_NONNULL device )
    //
    //! \brief   Checks if sector size and capacity are in sync between the SCSI layer performing translation
    //!         and the emulated ATA/NVMe device. This also checks the above sector size emulation is not in use.
    //!         That is more specific to old USB adapters that played that trick to get read/write working on XP.
    //!         This function is useful to detect issues like a drive had it's sector size changed but the SCSI
    //!         translator has not refreshed its device data to pick up the change.
    //
    //  Entry:
    //!   \param[in]  device - file descriptor
    //!
    //  Exit:
    //!   \return true = sector size emulation is active, false = sector size emulation is inactive, i.e. SATL reported
    //!   block size = device reported block size
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API bool is_Blocksize_And_Capacity_In_Sync(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  calculate_Checksum( uint8_t buf,  ) (OBSOLETE)
    //
    //! \brief  Calculates the ATA Spec. version of the checksum & returns the data
    //!         NOTE: 511th byte of the buffer will be changed.
    //!         This function has been replaced with a couple others in ata_helper_func.h since this is specific to ATA.
    //!
    //! A.14.7 Checksum
    //! The data structure checksum is the two?s complement of the sum of the first 511 bytes in the data structure.
    //! Each byte shall be added with eight-bit unsigned arithmetic and overflow shall be ignored. The sum of all 512
    //! bytes of the data structure shall be zero.
    //
    //! \deprecated Use the checksum functions in ata_helper_func.h instead
    //  Entry:
    //!   \param[in, out] pBuf = uint8_t buffer to perform checksum on
    //!   \param[in] blockSize = uint32_t block size
    //  Exit:
    //!   \return int SUCCESS if passes !SUCCESS if fails for some reason.
    //
    //-----------------------------------------------------------------------------
    M_DEPRECATED_REASON("Use the checksum functions in ata_helper_func.h instead")
    M_PARAM_RW_SIZE(1, 2)
    OPENSEA_TRANSPORT_API eReturnValues calculate_Checksum(uint8_t* M_NONNULL pBuf, uint32_t blockSize);

    //! \enum eCommandXferSizeType
    //! \brief Specify what way to calculate the transfer size for a command.
    //! \details This enum is meant to help simplify how to determine an appropriate
    //! transfer size given a specific type of operation being performed.
    //! Doing a read/write the way the OS does? Use COMMAND_XFER_SIZE_TYPE_DEFAULT.
    //! Pulling a log specific to the drive type? Use COMMAND_XFER_SIZE_TYPE_NATIVE.
    M_DECLARE_ENUM(eCommandXferSizeType,
        /*!< Default method, or the way the OS would talk to the drive.
        For ATA attached via SCSI/USB, essentially looks at SCSI type commands (read/write)
        to determine what transfer size to use. Same as NVMe via SCSI/USB*/
        COMMAND_XFER_SIZE_TYPE_DEFAULT,
        /*!< Allocate based on the native command set to the type of drive. For SAS, this is
        exactly the same as above, but for ATA attached over SCSI/USB, this determines a transfer
        size that should work when passing the command through to the device. Same with NVMe
        that is attached over USB or tri-mode HBA and passing commands through. */
        COMMAND_XFER_SIZE_TYPE_NATIVE
    );

    //! \brief  Gets the transfer size for a device based on the specified transfer size type.
    //! \details This function determines the appropriate transfer size for a device, taking into account OS limitations
    //!          and any hacks that may be necessary for compatibility. The \a xferSizeType used changes how this is calculated since
    //!          limits may vary depending on what you are doing and how the device is attached.
    //! \param[in] device = pointer to the device struct.
    //! \param[in] xferSizeType = the type of transfer size calculation to use (default or native).
    //! \return The transfer size in bytes that should be used for the device.
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API uint32_t get_Transfer_Size_For_Device(const tDevice* M_NONNULL device, eCommandXferSizeType xferSizeType);

    //-----------------------------------------------------------------------------
    //
    //  get_Sector_Count_For_Read_Write(const tDevice *device)
    //
    //! \brief  Gets the sectorCount based on the device interface. The value set is one that is most compatible across
    //! controllers/bridges and OSs
    //!         Will set 64K transfers for internal interfaces (SATA, SAS) and 32K for external (USB, IEEE1394)
    //
    //  Entry:
    //!   \param[in] device = pointer to the device struct.
    //
    //  Exit:
    //!   \return uint32_t value to use for a sector count
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API uint32_t get_Sector_Count_For_Read_Write(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  get_Sector_Count_For_512B_Based_XFers(const tDevice *device)
    //
    //! \brief  Gets the sectorCount based on the device interface for commands that are based on 512B transfer blocks.
    //!         The value set is one that is most compatible across controllers/bridges and OSs
    //!         Will set 64K transfers for internal interfaces (SATA, SAS) and 32K for external (USB, IEEE1394)
    //
    //  Entry:
    //!   \param[in] device = pointer to the device struct.
    //
    //  Exit:
    //!   \return uint32_t value to use for a sector count
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API uint32_t get_Sector_Count_For_512B_Based_XFers(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  get_Sector_Count_For_4096B_Based_XFers(const tDevice *device)
    //
    //! \brief  Gets the sectorCount based on the device interface for commands that are based on 4096B (4K) transfer
    //! blocks.
    //!         The value set is one that is most compatible across controllers/bridges and OSs
    //!         Will set 64K transfers for internal interfaces (SATA, SAS) and 32K for external (USB, IEEE1394)
    //
    //  Entry:
    //!   \param[in] device = pointer to the device struct.
    //
    //  Exit:
    //!   \return uint32_t value to use for a sector count
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1)
    OPENSEA_TRANSPORT_API uint32_t get_Sector_Count_For_4096B_Based_XFers(const tDevice* M_NONNULL device);

    //-----------------------------------------------------------------------------
    //
    //  align_LBA()
    //
    //! \brief   Description:  This function takes an LBA, then aligns it to the beginning of a physical block. The
    //! return value is the LBA at the beginning of the physical block.
    //
    //  Entry:
    //!   \param[in] device = file descriptor
    //!   \param[in] LBA = the LBA that will be checked for alignment
    //!
    //  Exit:
    //!   \return The aligned LBA
    //
    //-----------------------------------------------------------------------------
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API uint64_t align_LBA(const tDevice* M_NONNULL device, uint64_t LBA);

    OPENSEA_TRANSPORT_API void print_Command_Time(uint64_t timeInNanoSeconds);

    OPENSEA_TRANSPORT_API void print_Time(uint64_t timeInNanoSeconds);

    OPENSEA_TRANSPORT_API void write_JSON_To_File(void* M_NONNULL customData,
                                                  char* M_NONNULL message); // callback function

    typedef struct s_removeDuplicateDriveType
    {
        uint8_t csmi;
        uint8_t raid;
    } removeDuplicateDriveType;

    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API eReturnValues remove_Duplicate_Devices(tDevice* M_NONNULL           deviceList,
                                                                 volatile uint32_t* M_NONNULL numberOfDevices,
                                                                 removeDuplicateDriveType     rmvDevFlag);

    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API eReturnValues remove_Device(tDevice* M_NONNULL           deviceList,
                                                      uint32_t                     driveToRemoveIdx,
                                                      volatile uint32_t* M_NONNULL numberOfDevices);

    //! \brief Checks if the device is communicating with CSMI (Common Storage Management Interface)
    //! \param[in] device The device to check for CSMI communication
    //! \retval true if the device is communicating with CSMI
    //! \retval false if the device is not communicating with CSMI
    M_PARAM_RO(1) M_NODISCARD OPENSEA_TRANSPORT_API bool is_CSMI_Device(const tDevice* M_NONNULL device);

    //! \brief Returns true if the recording medium is removeable, false if not.
    //! \details This checks for the removable medium (rmb) bit in inquiry/identify data reported by
    //! the device. While this generally points to something like floppy/zipdisk/sdcard/etc that may
    //! be removed from the device, some devices will fake this bit for one reason or another.
    //! \param[in] device The device to check for removable media
    //! \retval true if the device reports removable medium
    //! \retval false if the device reports non-removable medium. I.E. Fixed medium like a hard drive
    M_PARAM_RO(1) M_NODISCARD OPENSEA_TRANSPORT_API bool is_Removable_Media(const tDevice* M_NONNULL device);

    //! \brief Compatibility forwarder for the legacy per-vendor passthrough hacks; the profile
    //! table (adapter_info.h) replaced it. The SAT-to-legacy runtime retry is driven by the
    //! profile's retryPassthroughType value (eRetryPTType), not by a call out of this table.
    //! \deprecated Use adapter_Apply_Profile() from adapter_info.h instead; legacy per-vendor passthrough hacks are now data from the adapter profile table.
    //! \param[in] device The device to set up passthrough hacks for
    //! \retval true if the passthrough hacks were successfully set up
    //! \retval false if the passthrough hacks could not be set up
    M_DEPRECATED_REASON("Switch to adapter_Apply_Profile() from adapter_info.h; legacy per-vendor passthrough hacks are now data from the adapter profile table")
    M_PARAM_RW(1) OPENSEA_TRANSPORT_API bool setup_Passthrough_Hacks_By_ID(tDevice* M_NONNULL device);

    //! \brief Returns tDevice structure size in bytes
    //! \retval size_t size of device struct
    M_NODISCARD OPENSEA_TRANSPORT_API M_CONST_FUNC size_t get_Device_Struct_size(void) M_UNSEQUENCED;

    //! \brief Returns the block version of the tDevice structure
    //! \retval uint32_t block version of the device struct
    M_NODISCARD OPENSEA_TRANSPORT_API M_CONST_FUNC uint32_t get_Device_Block_Version(void) M_UNSEQUENCED;

    //! \brief Initializes the tDevice structure to be used with get_Device().
    //! \param[in] device Pointer to the device struct.
    //! \param[in] deviceSize Size of the device struct. \sa get_Device_Struct_size()
    //! \param[in] blockVersion Device structure version. \sa get_Device_Block_Version()
    //! \retval 0 for successful initialization
    //! \retval -1 for unsucessful initialization or a bad parameter was passed
    M_PARAM_RW(1)
    M_NODISCARD OPENSEA_TRANSPORT_API int32_t initialize_Device_struct(tDevice* M_NONNULL device,
                                                                       uint32_t           deviceSize,
                                                                       uint32_t           blockVersion);

    //! \brief Returns DriveType from tDevice structure.
    //! \param[in] device Pointer to the device struct.
    //! \retval eDriveType enum value for DriveType from device struct
    //! \retval UNKNOWN_DRIVE if the device pointer is NULL
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API eDriveType get_Device_DriveType(const tDevice* M_NONNULL device);

    //! \brief Sets DriveType in tDevice structure.
    //! \param[in] device Pointer to the device struct.
    //! \param[in] driveType DriveType value to set in the device struct.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_DriveType(tDevice* M_NONNULL device, eDriveType driveType);

    //! \brief Returns ZonedType from tDevice structure.
    //! \param[in] device Pointer to the device struct.
    //! \retval eZonedDeviceType enum value for ZonedType from device struct
    //! \retval ZONED_TYPE_NOT_ZONED if the device pointer is NULL
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API eZonedDeviceType get_Device_Zoned_Type(const tDevice* M_NONNULL device);

    //! \brief Sets ZonedType in tDevice structure.
    //! \param[in] device Pointer to the device struct.
    //! \param[in] zonedType ZonedType value to set in the device struct.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_Zoned_Type(tDevice* M_NONNULL device, eZonedDeviceType zonedType);

    //! \brief Returns InterfaceType from tDevice structure.
    //! \param[in] device Pointer to the device struct.
    //! \retval eInterfaceType enum value for InterfaceType from device struct
    //! \retval UNKNOWN_INTERFACE if the device pointer is NULL
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC eInterfaceType
    get_Device_InterfaceType(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief Sets InterfaceType in tDevice structure.
    //! \param[in] device Pointer to the device struct.
    //! \param[in] interfaceType InterfaceType value to set in the device struct.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_InterfaceType(tDevice* M_NONNULL device, eInterfaceType interfaceType);

    //! \brief Returns MediaType from tDevice structure.
    //! \param[in] device Pointer to the device struct.
    //! \retval eMediaType enum value for MediaType from device struct
    //! \retval MEDIA_UNKNOWN if the device pointer is NULL
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC eMediaType get_Device_MediaType(const tDevice* M_NONNULL device)
        M_REPRODUCIBLE;

    //! \brief Sets MediaType in tDevice structure.
    //! \param[in] device Pointer to the device struct.
    //! \param[in] mediaType MediaType value to set in the device struct.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_MediaType(tDevice* M_NONNULL device, eMediaType mediaType);

    //! \brief Gets the current logical blocksize of the device
    //! \param[in] device Pointer to the device struct.
    //! \retval uint32_t value for the logical blocksize of the device.
    //! \retval 1 if the device pointer is NULL or blocksize is not set.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API uint32_t get_Device_BlockSize(const tDevice* M_NONNULL device);

    //! \brief Sets the logical blocksize of the device.
    //! \param[in] device Pointer to the device struct.
    //! \param[in] blockSize Logical blocksize value to set in the device struct.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_BlockSize(tDevice* M_NONNULL device, uint32_t blockSize);

    //! \brief Gets the physical blocksize of the device.
    //! \param[in] device Pointer to the device struct.
    //! \retval uint32_t value for the physical blocksize of the device.
    //! \retval 0 if the device pointer is NULL
    //! \note If physical blocksize is not set, it is assumed to be the same as the logical blocksize.
    //! \note Physical blocksize may not be available on some interfaces or devices if they are not
    //! capable of reporting a value different from the logical blocksize.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API uint32_t get_Device_PhyBlockSize(const tDevice* M_NONNULL device);

    //! \brief Sets the physical blocksize of the device.
    //! \param[in] device Pointer to the device struct.
    //! \param[in] phyBlockSize Physical blocksize value to set in the device struct.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_PhyBlockSize(tDevice* M_NONNULL device, uint32_t phyBlockSize);

    //! \brief Gets the logical sectors per physical sector of the device.
    //! \param[in] device Pointer to the device struct.
    //! \retval uint16_t value for the logical sectors per physical sector.
    //! \retval 1 if the device pointer is NULL or physical blocksize is not set.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint16_t
    get_Logical_Sectors_Per_Physical_Sector(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief Gets the child device blocksize of the device.
    //! \param[in] device Pointer to the device struct.
    //! \retval uint32_t value for the child device blocksize.
    //! \retval 1 if the device pointer is NULL or the bridge info is not valid.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint32_t get_Device_Child_BlockSize(const tDevice* M_NONNULL device)
        M_REPRODUCIBLE;

    //! \brief Sets the child device blocksize of the device.
    //! \param[in] device Pointer to the device struct.
    //! \param[in] blockSize Blocksize value to set in the child device struct.
    //! \note This is typically used for USB devices and others with a SCSI translator present. Since a SATL
    //! may provide a translation (for example masking to show as 4K blocks instead of 512B), this may report
    //! a different value than the translated device blocksize.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_Child_BlockSize(tDevice* M_NONNULL device, uint32_t blockSize);

    //! \brief Gets the child device physical blocksize of the device.
    //! \param[in] device Pointer to the device struct.
    //! \retval uint32_t value for the child device physical blocksize.
    //! \retval 1 if the device pointer is NULL or the bridge info is not valid.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint32_t
    get_Device_Child_PhyBlockSize(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief Sets the child device physical blocksize of the device.
    //! \param[in] device Pointer to the device struct.
    //! \param[in] phyBlockSize Physical blocksize value to set in the child device struct.
    //! \note The child device physical blocksize may not be available on some interfaces or devices.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_Child_PhyBlockSize(tDevice* M_NONNULL device, uint32_t phyBlockSize);

    //! \brief Gets the number of logical sectors per physical sector for the child device.
    //! \param[in] device Pointer to the device struct.
    //! \retval uint16_t value for the number of logical sectors per physical sector.
    //! \retval 1 if the device pointer is NULL or the bridge info is not valid.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint16_t
    get_Child_Logical_Sectors_Per_Physical_Sector(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief Gets the sector alignment of the device.
    //! \param[in] device Pointer to the device struct.
    //! \retval uint16_t value for the sector alignment.
    //! \retval 0 if the device pointer is NULL or the bridge info is not valid.
    //! \note Standards allowed for different logical sector alignments within a physical sector
    //! around the Windows XP days in order to allow drivers/operating systems to optimize their performance
    //! and minimize read-modify-write operations and performance penalties when using MBR partitioning at those times.
    //! Modern devices typically do not use different alignments anymore and will report 0.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint16_t get_Device_Sector_Alignment(const tDevice* M_NONNULL device)
        M_REPRODUCIBLE;

    //! \brief Sets the sector alignment of the device.
    //! \param[in] device Pointer to the device structure
    //! \param[in] sectorAlignment Value of the sector alignment to set
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_Sector_Alignment(tDevice* M_NONNULL device, uint16_t sectorAlignment);

    //! \brief Get the sector alignment of the child device
    //! \param[in] device Pointer to the device struct.
    //! \retval uint16_t value for the sector alignment of the child device.
    //! \retval 0 if the device pointer is NULL or the bridge info is not valid.
    //! \note Modern devices typically do not use different alignments anymore and will report 0.
    //! \note This function retrieves the sector alignment of the child device associated with the given tDevice. This value
    //! may or may not be masked by a SATL or other translator.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint16_t
    get_Device_Child_Sector_Alignment(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief Sets the sector alignment of the child device.
    //! \param[in] device Pointer to the device structure
    //! \param[in] sectorAlignment Value of the sector alignment to set
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_Child_Sector_Alignment(tDevice* M_NONNULL device, uint16_t sectorAlignment);

    //! \brief Get the maximum LBA of the device.
    //! \param[out] maxLba Pointer to the variable to store the maximum LBA.
    //! \param[in] device Pointer to the device structure.
    //! \retval 0 if the operation succeeds
    //! \retval -1 if maxLba pointer is NULL or device pointer is NULL
    //! \note Add one to this value if using it to calculate capacity. This is the last addressable block or
    //! valid value to pass in a read or write command for a single block. Values larger than this will cause
    //! devices to report ID/Address not found.
    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_NODISCARD OPENSEA_TRANSPORT_API int32_t get_Device_MaxLba(uint64_t* M_NONNULL      maxLba,
                                                                const tDevice* M_NONNULL device);

    //! \brief Returns the device MaxLba of the device
    //! \param[in] Pointer to the device structure
    //! \return uint64_t value of the maximum LBA of the device.
    //! \retval 0 is returned if the device pointer is NULL
    //! \note A device that is format corrupt will also report zero since there are no addressable
    //! blocks on the device until it has received the format command.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint64_t return_Device_MaxLba(const tDevice* M_NONNULL device)
        M_REPRODUCIBLE;

    //! \brief Sets the maximum LBA of the device.
    //! \param[in] device Pointer to the device structure
    //! \param[in] maxLba Value of the maximum LBA to set
    //! \note This function does not perform any validation on the maxLba value.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_MaxLba(tDevice* M_NONNULL device, uint64_t maxLba);

    //! \brief Gets the maximum LBA of the child device.
    //! \param[out] maxLba Pointer to the variable to store the maximum LBA.
    //! \param[in] device Pointer to the device structure.
    //! \retval 0 if the operation succeeds
    //! \retval -1 if maxLba pointer is NULL or device pointer is NULL
    //! \note Add one to this value if using it to calculate capacity. This is the last addressable block or
    //! valid value to pass in a read or write command for a single block. Values larger than this will cause
    //! devices to report ID/Address not found. 
    //! \note A child device may report something different if the SATL or other translator performs address translation.
    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_NODISCARD OPENSEA_TRANSPORT_API int32_t get_Device_Child_MaxLba(uint64_t* M_NONNULL      maxLba,
                                                                      const tDevice* M_NONNULL device);

    //! \brief Returns the maximum LBA of the child device.
    //! \param[in] device Pointer to the device structure.
    //! \retval Maximum LBA of the child device.
    //! \retval 0 if the device is NULL or the bridge info is not valid
    //! \note Add one to this value if using it to calculate capacity. This is the last addressable block or
    //! valid value to pass in a read or write command for a single block. Values larger than this will cause
    //! devices to report ID/Address not found. 
    //! \note A child device may report something different if the SATL or other translator performs address translation.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint64_t return_Device_Child_MaxLba(const tDevice* M_NONNULL device)
        M_REPRODUCIBLE;

    //! \brief Sets the maximum LBA of the child device.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] maxLba Value of the maximum LBA to set
    //! \note This function does not perform any validation on the maxLba value.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_Child_MaxLba(tDevice* M_NONNULL device, uint64_t maxLba);

    //! \brief Returns the LUN (logical unit number) of the device.
    //! \param[in] device Pointer to the device structure.
    //! \retval LUN of the device.
    //! \retval 0 if the device is NULL or LUN is not set or has no meaning on this type of device.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint32_t get_Device_LUN(const tDevice* M_NONNULL device)
        M_REPRODUCIBLE;

    //! \brief Retrieves the serial number of the device.
    //! \param[in] dest_serialNumber Pointer to the destination array where the serial number will be copied.
    //! \param[in] dest_len Length of the destination array.
    //! \param[in] device Pointer to the device structure.
    //! \retval Number of bytes copied to the destination array.
    //! \retval 0 if dest_serialNumber is NULL or the copy fails.
    M_PARAM_RW_SIZE(1, 2)
    M_PARAM_RO(3)
    M_NODISCARD OPENSEA_TRANSPORT_API int32_t get_Device_serialNumber(char* M_NONNULL          dest_serialNumber,
                                                                      size_t                   dest_len,
                                                                      const tDevice* M_NONNULL device);

    //! \brief Returns the serial number of the device.
    //! \param[in] device Pointer to the device structure.
    //! \retval Pointer to the serial number string.
    //! \retval Empty string if the device is NULL or the serial number is not set.
    //! \note The returned string is owned by the device structure and should not be modified or freed by the caller.
    M_PARAM_RO(1)
    M_NODISCARD
    M_RETURNS_NONNULL
    OPENSEA_TRANSPORT_API M_PURE_FUNC const char* M_NONNULL return_Device_Serial_Number(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief Sets the serial number of the device.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] serialnumber Pointer to the serial number string to be set. Must be null terminated
    //! \retval SUCCESS if the serial number was successfully set.
    //! \retval BAD_PARAMETER if the device or serial number is NULL.
    //! \retval STRING_TRUNCATED if the serial number was truncated.
    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_NULL_TERM_STRING(2)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Serial_Number(tDevice * M_NONNULL device, const char* M_NONNULL serialnumber);

    //! \brief Sets the serial number of the device with a specified length.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] serialnumber Pointer to the serial number string to be set. Does not need null termination. Copies until null or length reached.
    //! \param[in] length Length of the serial number string.
    //! \retval SUCCESS if the serial number was successfully set.
    //! \retval BAD_PARAMETER if the device or serial number is NULL or length is 0.
    //! \retval STRING_TRUNCATED if the serial number was truncated.
    M_PARAM_RW(1)
    M_PARAM_RO_SIZE(2, 3)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Serial_Number_Length(tDevice * M_NONNULL device, const char* M_NONNULL serialnumber, size_t length);

    //! \brief Returns the child serial number of the device.
    //! \param[in] device Pointer to the device structure.
    //! \retval Pointer to the child serial number string. Returns an empty string if the device is NULL or the bridge info is not valid.
    //! \note The returned string is owned by the device structure and should not be modified or freed by the caller.
    M_PARAM_RO(1)
    M_NODISCARD
    M_RETURNS_NONNULL
    OPENSEA_TRANSPORT_API M_PURE_FUNC const char* M_NONNULL return_Device_Child_Serial_Number(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief Sets the child serial number of the device.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] serialnumber Pointer to the serial number string to be set. Must be null terminated.
    //! \retval SUCCESS if the serial number was successfully set.
    //! \retval BAD_PARAMETER if the device or serial number is NULL.
    //! \retval STRING_TRUNCATED if the serial number was truncated.
    //! \note A successful set also marks the bridge info in the device as valid.
    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_NULL_TERM_STRING(2)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Child_Serial_Number(tDevice * M_NONNULL device, const char* M_NONNULL serialnumber);

    //! \brief Sets the child serial number of the device with a specified length.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] serialnumber Pointer to the serial number string to be set. Does not need null termination. Copies until null or length reached.
    //! \param[in] length Length of the serial number string.
    //! \retval SUCCESS if the serial number was successfully set.
    //! \retval BAD_PARAMETER if the device or serial number is NULL or length is 0.
    //! \retval STRING_TRUNCATED if the serial number was truncated.
    //! \note A successful set also marks the bridge info in the device as valid.
    M_PARAM_RW(1)
    M_PARAM_RO_SIZE(2, 3)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Child_Serial_Number_Length(tDevice * M_NONNULL device, const char* M_NONNULL serialnumber, size_t length);

    //! \brief Returns the length of the serial number string in the device.
    //! \retval size_t Length of the serial number string, including the null terminator.
    //! \note This length is constant and defined by SERIAL_NUM_LEN + 1.
    M_NODISCARD OPENSEA_TRANSPORT_API M_CONST_FUNC size_t get_Device_serialNumber_length(void) M_UNSEQUENCED;

    //! \brief Retrieves the T10 vendor identifier string from the device.
    //! \param[in] dest_T10_vendor_ident Pointer to the destination array where the T10 vendor identifier will be copied.
    //! \param[in] dest_len Length of the destination array.
    //! \param[in] device Pointer to the device structure.
    //! \retval int32_t Number of bytes copied to the destination array.
    //! \retval 0 if an error occurs.
    M_PARAM_RW_SIZE(1, 2)
    M_PARAM_RO(3)
    M_NODISCARD OPENSEA_TRANSPORT_API int32_t get_Device_T10_vendor_ident(char* M_NONNULL dest_T10_vendor_ident,
                                                                          size_t          dest_len,
                                                                          const tDevice* M_NONNULL device);

    //! \brief Sets the vendor ID of the device.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] vendorID Pointer to the vendor ID string to be set. Must be NULL terminated
    //! \retval SUCCESS if the vendor ID was successfully set.
    //! \retval BAD_PARAMETER if the device or vendor ID is NULL.
    //! \retval STRING_TRUNCATED if the vendor ID was truncated.
    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_NULL_TERM_STRING(2)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Vendor_ID(tDevice * M_NONNULL device, const char* M_NONNULL vendorID);

    //! \brief Sets the vendor ID of the device with a specified length.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] vendorID Pointer to the vendor ID string to be set. May be null terminated. Copies until null or length is reached.
    //! \param[in] length Length of the vendor ID string.
    //! \retval SUCCESS if the vendor ID was successfully set.
    //! \retval BAD_PARAMETER if the device or vendor ID is NULL.
    //! \retval STRING_TRUNCATED if the vendor ID was truncated.
    M_PARAM_RW(1)
    M_PARAM_RO_SIZE(2, 3)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Vendor_ID_Length(tDevice * M_NONNULL device, const char* M_NONNULL vendorID, size_t length);

    //! \brief Returns the length of the T10 vendor identification string in the device structure.
    //! \retval size_t Length of the T10 vendor identification string, including the null terminator.
    M_NODISCARD OPENSEA_TRANSPORT_API M_CONST_FUNC size_t get_Device_T10_vendor_ident_length(void) M_UNSEQUENCED;

    //! \brief Returns the vendor ID of the device.
    //! \param[in] device Pointer to the device structure.
    //! \retval const char* Pointer to the vendor ID string. Returns an empty string if the device is NULL.
    //! \note The returned string is owned by the device structure and should not be modified or freed by the caller.
    M_PARAM_RO(1)
    M_NODISCARD
    M_RETURNS_NONNULL
    OPENSEA_TRANSPORT_API M_PURE_FUNC const char* M_NONNULL return_Device_Vendor_ID(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief Returns the product identification string of the device. Also known as the model number.
    //! \param[in] dest_product_identification Pointer to the destination array where the product identification string will be copied.
    //! \param[in] dest_len Length of the destination array.
    //! \param[in] device Pointer to the device structure.
    //! \retval int32_t Number of bytes copied. Returns a 0 if an error occurs.
    M_PARAM_RW_SIZE(1, 2)
    M_PARAM_RO(3)
    M_NODISCARD OPENSEA_TRANSPORT_API int32_t
    get_Device_product_identification(char* M_NONNULL          dest_product_identification,
                                      size_t                   dest_len,
                                      const tDevice* M_NONNULL device);

    //! \brief Returns the product ID of the device.
    //! \param[in] device Pointer to the device structure.
    //! \retval const char* Pointer to the product ID string. Returns an empty string if the device is NULL.
    //! \note The returned string is owned by the device structure and should not be modified or freed by the caller.
    M_PARAM_RO(1)
    M_NODISCARD
    M_RETURNS_NONNULL
    OPENSEA_TRANSPORT_API M_PURE_FUNC const char* M_NONNULL return_Device_Product_ID(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief Returns the child product ID of the device.
    //! \param[in] device Pointer to the device structure.
    //! \retval const char* Pointer to the child product ID string.
    //! \retval Empty string if the device is NULL or the bridge info is not valid.
    //! \note The returned string is owned by the device structure and should not be modified or freed by the caller.
    M_PARAM_RO(1)
    M_NODISCARD
    M_RETURNS_NONNULL
    OPENSEA_TRANSPORT_API M_PURE_FUNC const char* M_NONNULL return_Device_Child_Product_ID(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief Sets the product ID of the device.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] productID Pointer to the product ID string.
    //! \retval SUCCESS if the product ID was successfully set.
    //! \retval BAD_PARAMETER if the device or product ID is NULL.
    //! \retval STRING_TRUNCATED if the product ID was truncated.
    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_NULL_TERM_STRING(2)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Product_ID(tDevice * M_NONNULL device, const char* M_NONNULL productID);

    //! \brief Sets the product ID of the device with a specified length.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] productID Pointer to the product ID string.
    //! \param[in] length Length of the product ID string.
    //! \retval SUCCESS if the product ID was successfully set.
    //! \retval BAD_PARAMETER if the device or product ID is NULL.
    //! \retval STRING_TRUNCATED if the product ID was truncated.
    M_PARAM_RW(1)
    M_PARAM_RO_SIZE(2, 3)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Product_ID_Length(tDevice * M_NONNULL device, const char* M_NONNULL productID, size_t length);

    //! \brief Sets the child product ID of the device.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] productID Pointer to the child product ID string.
    //! \retval SUCCESS if the child product ID was successfully set.
    //! \retval BAD_PARAMETER if the device or child product ID is NULL.
    //! \retval STRING_TRUNCATED if the child product ID was truncated.
    //! \note A successful set also marks the bridge info in the device as valid.
    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_NULL_TERM_STRING(2)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Child_Product_ID(tDevice * M_NONNULL device, const char* M_NONNULL productID);

    //! \brief Sets the child product ID of the device with a specified length.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] productID Pointer to the child product ID string.
    //! \param[in] length Length of the child product ID string.
    //! \retval SUCCESS if the child product ID was successfully set.
    //! \retval BAD_PARAMETER if the device or child product ID is NULL.
    //! \retval STRING_TRUNCATED if the child product ID was truncated.
    //! \note A successful set also marks the bridge info in the device as valid.
    M_PARAM_RW(1)
    M_PARAM_RO_SIZE(2, 3)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Child_Product_ID_Length(tDevice * M_NONNULL device, const char* M_NONNULL productID, size_t length);

    //! \brief Returns the length of the product identification string in the device.
    //! \retval size_t Length of the product identification string.
    M_NODISCARD OPENSEA_TRANSPORT_API M_CONST_FUNC size_t get_Device_product_identification_length(void) M_UNSEQUENCED;

    //! \brief Retrieves the product revision string from the device. Also known as the firmware version.
    //! \param[in] dest_product_revision Pointer to the destination array where the product revision string will be copied.
    //! \param[in] dest_len Length of the destination array.
    //! \param[in] device Pointer to the device structure.
    //! \retval int32_t Number of bytes copied. Returns 0 if the destination pointer is NULL or the copy fails.
    M_PARAM_RW_SIZE(1, 2)
    M_PARAM_RO(3)
    M_NODISCARD OPENSEA_TRANSPORT_API int32_t get_Device_product_revision(char* M_NONNULL dest_product_revision,
                                                                          size_t          dest_len,
                                                                          const tDevice* M_NONNULL device);

    //! \brief Returns the device product revision string. Also known as the firmware version.
    //! \param[in] device Pointer to the device structure.
    //! \retval const char* Pointer to the product revision string.
    //! \note The returned string is owned by the device structure and should not be modified or freed by the caller.
    M_PARAM_RO(1)
    M_NODISCARD
    M_RETURNS_NONNULL
    OPENSEA_TRANSPORT_API M_PURE_FUNC const char* M_NONNULL return_Device_Product_Revision(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief Returns the child device product revision string. Also known as the firmware version.
    //! \param[in] device Pointer to the device structure.
    //! \retval const char* Pointer to the child product revision string.
    //! \note The returned string is owned by the device structure and should not be modified or freed by the caller.
    M_PARAM_RO(1)
    M_NODISCARD
    M_RETURNS_NONNULL
    OPENSEA_TRANSPORT_API M_PURE_FUNC const char* M_NONNULL return_Device_Child_Product_Revision(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief Sets the device product revision string. Also known as the firmware version.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] productRev Pointer to the product revision string.
    //! \retval SUCCESS if the product revision was successfully set.
    //! \retval BAD_PARAMETER if the device or product revision is NULL.
    //! \retval STRING_TRUNCATED if the product revision was truncated.
    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_NULL_TERM_STRING(2)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Product_Revision(tDevice * M_NONNULL device, const char* M_NONNULL productRev);

    //! \brief Sets the device product revision string with a specified length. Also known as the firmware version.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] productRev Pointer to the product revision string.
    //! \param[in] length Length of the product revision string.
    //! \retval SUCCESS if the product revision was successfully set.
    //! \retval BAD_PARAMETER if the device or product revision is NULL.
    //! \retval STRING_TRUNCATED if the product revision was truncated.
    M_PARAM_RW(1)
    M_PARAM_RO_SIZE(2, 3)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Product_Revision_Length(tDevice * M_NONNULL device, const char* M_NONNULL productRev, size_t length);

    //! \brief Sets the child device product revision string. Also known as the firmware version.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] productRev Pointer to the product revision string.
    //! \retval SUCCESS if the product revision was successfully set.
    //! \retval BAD_PARAMETER if the device or product revision is NULL.
    //! \retval STRING_TRUNCATED if the product revision was truncated.
    //! \note A successful set also marks the bridge info in the device as valid.
    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_NULL_TERM_STRING(2)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Child_Product_Revision(tDevice * M_NONNULL device, const char* M_NONNULL productRev);

    //! \brief Sets the child device product revision string with a specified length. Also known as the firmware version.
    //! \param[in] device Pointer to the device structure.
    //! \param[in] productRev Pointer to the product revision string.
    //! \param[in] length Length of the product revision string.
    //! \retval SUCCESS if the product revision was successfully set.
    //! \retval BAD_PARAMETER if the device or product revision is NULL.
    //! \retval STRING_TRUNCATED if the product revision was truncated.
    //! \note A successful set also marks the bridge info in the device as valid.
    M_PARAM_RW(1)
    M_PARAM_RO_SIZE(2, 3)
    M_NODISCARD OPENSEA_TRANSPORT_API eReturnValues set_Device_Child_Product_Revision_Length(tDevice * M_NONNULL device, const char* M_NONNULL productRev, size_t length);

    //! \brief Returns the length of the product revision string in the device structure.
    //! \retval size_t Length of the product revision string.
    M_NODISCARD OPENSEA_TRANSPORT_API M_CONST_FUNC size_t get_Device_product_revision_length(void) M_UNSEQUENCED;

    //! \brief Retrieves the world wide name of the device.
    //! \param[out] worldWideName Pointer to the variable where the world wide name will be stored.
    //! \param[in] device Pointer to the device structure.
    //! \retval 0 if the world wide name was successfully retrieved.
    //! \retval -1 if the worldWideName pointer is NULL.
    M_PARAM_RW(1)
    M_PARAM_RO(2)
    M_NODISCARD OPENSEA_TRANSPORT_API int32_t get_Device_worldWideName(uint64_t* M_NONNULL      worldWideName,
                                                                       const tDevice* M_NONNULL device);

    //! \brief Returns the child device world wide name.
    //! \param[in] device Pointer to the device structure.
    //! \retval uint64_t World wide name of the child device.
    //! \retval 0 if the device is NULL or the bridge info is not valid
    //! \note old devices may not have a WWN. If the device uses NAA format 6 (extended) this is only the first 64 bits.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint64_t return_Device_Child_WorldWideName(const tDevice* M_NONNULL device)
        M_REPRODUCIBLE;

    //! \brief Sets the device World Wide Name value
    //! \param[in] device Pointer to the device structure.
    //! \param[in] worldWideName The world wide name value to set for the device.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_WorldWideName(tDevice *M_NONNULL device, uint64_t worldWideName);

    //! \brief Sets the child device World Wide Name value
    //! \param[in] device Pointer to the device structure.
    //! \param[in] worldWideName The world wide name value to set for the child device.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API void set_Device_Child_WorldWideName(tDevice *M_NONNULL device, uint64_t worldWideName);

    //! \brief Returns a copy of the last command sense data from the device.
    //! \param[in] dest_lastCommandSenseData Pointer to the destination array where the last command sense data will be copied.
    //! \param[in] dest_len Size of the destination array.
    //! \param[in] device Pointer to the device structure.
    //! \retval int32_t Number of bytes copied.
    //! \retval 0 if device is NULL or dest_lastCommandSenseData is NULL.
    M_PARAM_WO_SIZE(1, 2)
    M_PARAM_RO(3)
    M_NODISCARD OPENSEA_TRANSPORT_API int32_t
    get_Device_lastCommandSenseData(uint8_t* M_NONNULL       dest_lastCommandSenseData,
                                    size_t                   dest_len,
                                    const tDevice* M_NONNULL device);

    //! \brief Returns the length of the last command sense data array in the device structure.
    //! \return size_t Size of the last command sense data array.
    M_NODISCARD OPENSEA_TRANSPORT_API M_CONST_FUNC size_t get_Device_lastCommandSenseData_length(void) M_UNSEQUENCED;

    //! \brief Returns the last error value recorded from issuing IO/system calls
    //! using this device handle.
    //! \returns system error value as a uint32. May require conversion to native system type before it can be passed to
    //! translation functions for the error value.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint32_t
    get_Device_OS_Info_Last_Error(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief Sets the verbosity level in the tDevice struct.
    //! \param[in] verbosity The verbose level to set. Must be one of
    //!     VERBOSITY_QUIET = 0
    //!     VERBOSITY_DEFAULT = 1
    //!     VERBOSITY_COMMAND_NAMES = 2
    //!     VERBOSITY_COMMAND_VERBOSE = 3
    //!     VERBOSITY_BUFFERS = 4
    //! \param[in] device = pointer to the device struct.
    //! \return int32_t non zero value if error
    M_PARAM_RW(2)
    M_NODISCARD OPENSEA_TRANSPORT_API int32_t set_Device_Verbosity_Level(int32_t verbosity, tDevice* M_NONNULL device);

    //! \brief Sets the verbosity level in the tDevice struct using the eVerbosityLevels enum.
    //! \details This function takes an already created tDevice and modifies the current verbosity level to the one
    //! specified. The previously set verbosity level is returned when this is changed. If attempting to set a level
    //! higher than the maximum value of the enum, then the highest supported level will be set. Same applies for
    //! attempting to set a level lower than the lowest value allowed by the enum.
    //! \param[in] device Pointer to the tDevice struct. Must not be null.
    //! \param[in] verbosity The verbosity level to set, specified as an eVerbosityLevels enum.
    //! \return Previously set verbosity level. Can be stored to return to this level again later as needed.
    M_PARAM_RW(1)
    OPENSEA_TRANSPORT_API eVerbosityLevels set_tDevice_Verbosity(tDevice* M_NONNULL device, eVerbosityLevels verbosity);

    //! \brief Returns the current verbosity level set for the device
    //! \param[in] device Pointer to the tDevice structure
    //! \returns eVerbosityLevels for the current verbose level.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API eVerbosityLevels get_Device_Verbosity(const tDevice* M_NONNULL device);

    //! \brief  Returns os_info scsiAddress host in tDevice.
    //! \param[in] device = pointer to the device struct.
    //! \return uint8_t os_info scsiAddress host in device struct.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint8_t
    get_Device_os_info_scsiAddress_host(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief  Returns os_info scsiAddress channel in tDevice.
    //! \param[in] device = pointer to the device struct.
    //! \return uint8_t os_info scsiAddress channel in device struct.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint8_t
    get_Device_os_info_scsiAddress_channel(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief  Returns os_info scsiAddress target in tDevice.
    //! \param[in] device = pointer to the device struct.
    //! \return uint8_t os_info scsiAddress target in device struct.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint8_t
    get_Device_os_info_scsiAddress_target(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

    //! \brief  Returns os_info scsiAddress lun in tDevice.
    //! \param[in] device = pointer to the device struct.
    //! \return uint8_t os_info scsiAddress lun in device struct.
    M_PARAM_RO(1)
    M_NODISCARD OPENSEA_TRANSPORT_API M_PURE_FUNC uint8_t
    get_Device_os_info_scsiAddress_lun(const tDevice* M_NONNULL device) M_REPRODUCIBLE;

#if defined(_DEBUG)
    //! \brief Prints the size of the tDevice structure for debugging purposes.
    void print_tDevice_Size(void);
#endif //_DEBUG

    //! \brief Prints out useful low-level information from the device structure to the screen
    //! \param[in] device = file descriptor from an opened device
    M_PARAM_RO(1) OPENSEA_TRANSPORT_API void print_Low_Level_Info(const tDevice* M_NONNULL device);

#if defined(__cplusplus)
} // extern "C"
#endif
