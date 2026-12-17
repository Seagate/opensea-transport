// SPDX-License-Identifier: MPL-2.0

//! \file scsi_helper.h
//! \brief Defines the constants structures to help with SCSI implementation
//! \copyright
//! Do NOT modify or remove this copyright and license
//!
//! Copyright (c) 2012-2026 Seagate Technology LLC and/or its Affiliates, All Rights Reserved
//!
//! This software is subject to the terms of the Mozilla Public License, v. 2.0.
//! If a copy of the MPL was not distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

#include "ata_helper.h"
#include "common_public.h"
#include "common_types.h"
#include "memory_safety.h"
#include "type_conversion.h"

#if defined(__cplusplus)
extern "C"
{
#endif

//! \def INQ_RETURN_DATA_LENGTH_SCSI2
//! \brief The standardized response length for SCSI-2 inquiry data
//! \note Actual response length from the device may vary
#define INQ_RETURN_DATA_LENGTH_SCSI2 (36)

//! \def INQ_RETURN_DATA_LENGTH
//! \brief The standardized response length for modern SCSI inquiry data
//! \note Actual response length from the device may vary. All fields beyond byte 96 are vendor unique
#define INQ_RETURN_DATA_LENGTH       (96)

//! \def INQ_DATA_T10_VENDOR_ID_LEN
//! \brief Length of the T10 vendor ID field in the inquiry data, in bytes
//! \details This is defined to 8 for the 8bytes for this string in the standard.
//! This does NOT include space for null termination!
#define INQ_DATA_T10_VENDOR_ID_LEN   (8)

//! \def INQ_DATA_PRODUCT_ID_LEN
//! \brief Length of the product ID field in the inquiry data, in bytes. Also called the model number.
//! \details This is defined to 16 for the 16 bytes for this string in the standard.
//! This does NOT include space for null termination!
#define INQ_DATA_PRODUCT_ID_LEN      (16)

//! \def INQ_DATA_PRODUCT_REV_LEN
//! \brief Length of the product revision field in the inquiry data, in bytes
//! \details This is defined to 4 for the 4 bytes for this string in the standard.
//! This does NOT include space for null termination!
#define INQ_DATA_PRODUCT_REV_LEN     (4)

//! \enum eInquiryResponseFormat
//! \brief Enumerates the possible response formats for SCSI inquiry data.
//! \details The format of the response affects parsing and what drive capabilities
//! are expected. SCSI (SCSI-1) uses a very basic format with most data being vendor specific.
//! CCS (Common Command Set) format was nearly identical to the modern format. It is a good way to
//! identify when additional capabilities are supported by the device.
//! The current response format (2) is found in all modern devices and most likely to be used to parse
//! the returned inquiry data today.
    enum eInquiryResponseFormat
    {
        INQ_RESPONSE_FMT_SCSI    = 0, //!< original SCSI & SASI response format - basically all vendor unique information
        INQ_RESPONSE_FMT_CCS     = 1, //!< SCSI common command set definition. More or less meets modern requirements
        INQ_RESPONSE_FMT_CURRENT = 2, //!< SCSI2 and later all use this format to report inquiry data
    };

    //! \def INQ_MAX_VERSION_DESCRIPTORS
    //! \brief Maximum number of version descriptors in the inquiry data in SCSI-3 standards family
#define INQ_MAX_VERSION_DESCRIPTORS (8)

    //! \enum eSCSIVersionEnum
    //! \brief Enumerates the various SCSI versions from inquiry, but translated
    //! into a convenient enum. Do not use this to compare with raw inquiry data
    //! directly.
    //! \details The old EMCA/ISO/ANSI version number bit field is changed to the corresponding
    //! SCSI standard version to simplify these comparisons and usage.
    //! \note Most raw enum values match the value you will see in the T10 standards exactly, so a raw
    //! enum to int comparison should largely work, however it is not recommended.
    //! As mentioned above, only the old bitfield style  representation that set values like 80h or 81h,
    //! etc are mapped to the closest SCSI (ansi) version and are not represented in the enum.
    typedef enum M_CLOSED_ENUM eSCSIVersionEnum
    {
        SCSI_VERSION_SASI        = 0,
        SCSI_VERSION_NO_STANDARD = 0,
        SCSI_VERSION_SCSI        = 1,
        SCSI_VERSION_SCSI2       = 2,
        SCSI_VERSION_SPC         = 3,
        SCSI_VERSION_SPC_2       = 4,
        SCSI_VERSION_SPC_3       = 5,
        SCSI_VERSION_SPC_4       = 6,
        SCSI_VERSION_SPC_5       = 7,
        SCSI_VERSION_SPC_6       = 0x0D,
        SCSI_VERSION_SPC_7       = 0x0E,
        // 0Fh to 3Fh Reserved
        SCSI_VERSION_RESERVED_0F = 0x0F,
        SCSI_VERSION_RESERVED_10 = 0x10,
        SCSI_VERSION_RESERVED_11 = 0x11,
        SCSI_VERSION_RESERVED_12 = 0x12,
        SCSI_VERSION_RESERVED_13 = 0x13,
        SCSI_VERSION_RESERVED_14 = 0x14,
        SCSI_VERSION_RESERVED_15 = 0x15,
        SCSI_VERSION_RESERVED_16 = 0x16,
        SCSI_VERSION_RESERVED_17 = 0x17,
        SCSI_VERSION_RESERVED_18 = 0x18,
        SCSI_VERSION_RESERVED_19 = 0x19,
        SCSI_VERSION_RESERVED_1A = 0x1A,
        SCSI_VERSION_RESERVED_1B = 0x1B,
        SCSI_VERSION_RESERVED_1C = 0x1C,
        SCSI_VERSION_RESERVED_1D = 0x1D,
        SCSI_VERSION_RESERVED_1E = 0x1E,
        SCSI_VERSION_RESERVED_1F = 0x1F,
        SCSI_VERSION_RESERVED_20 = 0x20,
        SCSI_VERSION_RESERVED_21 = 0x21,
        SCSI_VERSION_RESERVED_22 = 0x22,
        SCSI_VERSION_RESERVED_23 = 0x23,
        SCSI_VERSION_RESERVED_24 = 0x24,
        SCSI_VERSION_RESERVED_25 = 0x25,
        SCSI_VERSION_RESERVED_26 = 0x26,
        SCSI_VERSION_RESERVED_27 = 0x27,
        SCSI_VERSION_RESERVED_28 = 0x28,
        SCSI_VERSION_RESERVED_29 = 0x29,
        SCSI_VERSION_RESERVED_2A = 0x2A,
        SCSI_VERSION_RESERVED_2B = 0x2B,
        SCSI_VERSION_RESERVED_2C = 0x2C,
        SCSI_VERSION_RESERVED_2D = 0x2D,
        SCSI_VERSION_RESERVED_2E = 0x2E,
        SCSI_VERSION_RESERVED_2F = 0x2F,
        SCSI_VERSION_RESERVED_30 = 0x30,
        SCSI_VERSION_RESERVED_31 = 0x31,
        SCSI_VERSION_RESERVED_32 = 0x32,
        SCSI_VERSION_RESERVED_33 = 0x33,
        SCSI_VERSION_RESERVED_34 = 0x34,
        SCSI_VERSION_RESERVED_35 = 0x35,
        SCSI_VERSION_RESERVED_36 = 0x36,
        SCSI_VERSION_RESERVED_37 = 0x37,
        SCSI_VERSION_RESERVED_38 = 0x38,
        SCSI_VERSION_RESERVED_39 = 0x39,
        SCSI_VERSION_RESERVED_3A = 0x3A,
        SCSI_VERSION_RESERVED_3B = 0x3B,
        SCSI_VERSION_RESERVED_3C = 0x3C,
        SCSI_VERSION_RESERVED_3D = 0x3D,
        SCSI_VERSION_RESERVED_3E = 0x3E,
        SCSI_VERSION_RESERVED_3F = 0x3F,
        // 45h to 47h Reserved
        SCSI_VERSION_RESERVED_45 = 0x45,
        SCSI_VERSION_RESERVED_46 = 0x46,
        SCSI_VERSION_RESERVED_47 = 0x47,
        // 4Dh to 7Fh Reserved
        SCSI_VERSION_RESERVED_4D = 0x4D,
        SCSI_VERSION_RESERVED_4E = 0x4E,
        SCSI_VERSION_RESERVED_4F = 0x4F,
        SCSI_VERSION_RESERVED_50 = 0x50,
        SCSI_VERSION_RESERVED_51 = 0x51,
        SCSI_VERSION_RESERVED_52 = 0x52,
        SCSI_VERSION_RESERVED_53 = 0x53,
        SCSI_VERSION_RESERVED_54 = 0x54,
        SCSI_VERSION_RESERVED_55 = 0x55,
        SCSI_VERSION_RESERVED_56 = 0x56,
        SCSI_VERSION_RESERVED_57 = 0x57,
        SCSI_VERSION_RESERVED_58 = 0x58,
        SCSI_VERSION_RESERVED_59 = 0x59,
        SCSI_VERSION_RESERVED_5A = 0x5A,
        SCSI_VERSION_RESERVED_5B = 0x5B,
        SCSI_VERSION_RESERVED_5C = 0x5C,
        SCSI_VERSION_RESERVED_5D = 0x5D,
        SCSI_VERSION_RESERVED_5E = 0x5E,
        SCSI_VERSION_RESERVED_5F = 0x5F,
        SCSI_VERSION_RESERVED_60 = 0x60,
        SCSI_VERSION_RESERVED_61 = 0x61,
        SCSI_VERSION_RESERVED_62 = 0x62,
        SCSI_VERSION_RESERVED_63 = 0x63,
        SCSI_VERSION_RESERVED_64 = 0x64,
        SCSI_VERSION_RESERVED_65 = 0x65,
        SCSI_VERSION_RESERVED_66 = 0x66,
        SCSI_VERSION_RESERVED_67 = 0x67,
        SCSI_VERSION_RESERVED_68 = 0x68,
        SCSI_VERSION_RESERVED_69 = 0x69,
        SCSI_VERSION_RESERVED_6A = 0x6A,
        SCSI_VERSION_RESERVED_6B = 0x6B,
        SCSI_VERSION_RESERVED_6C = 0x6C,
        SCSI_VERSION_RESERVED_6D = 0x6D,
        SCSI_VERSION_RESERVED_6E = 0x6E,
        SCSI_VERSION_RESERVED_6F = 0x6F,
        SCSI_VERSION_RESERVED_70 = 0x70,
        SCSI_VERSION_RESERVED_71 = 0x71,
        SCSI_VERSION_RESERVED_72 = 0x72,
        SCSI_VERSION_RESERVED_73 = 0x73,
        SCSI_VERSION_RESERVED_74 = 0x74,
        SCSI_VERSION_RESERVED_75 = 0x75,
        SCSI_VERSION_RESERVED_76 = 0x76,
        SCSI_VERSION_RESERVED_77 = 0x77,
        SCSI_VERSION_RESERVED_78 = 0x78,
        SCSI_VERSION_RESERVED_79 = 0x79,
        SCSI_VERSION_RESERVED_7A = 0x7A,
        SCSI_VERSION_RESERVED_7B = 0x7B,
        SCSI_VERSION_RESERVED_7C = 0x7C,
        SCSI_VERSION_RESERVED_7D = 0x7D,
        SCSI_VERSION_RESERVED_7E = 0x7E,
        SCSI_VERSION_RESERVED_7F = 0x7F,
        // 85h to 87h Reserved
        SCSI_VERSION_RESERVED_85 = 0x85,
        SCSI_VERSION_RESERVED_86 = 0x86,
        SCSI_VERSION_RESERVED_87 = 0x87,
        // 8Dh to FFh Reserved
        SCSI_VERSION_RESERVED_8D = 0x8D,
        SCSI_VERSION_RESERVED_8E = 0x8E,
        SCSI_VERSION_RESERVED_8F = 0x8F,
        SCSI_VERSION_RESERVED_90 = 0x90,
        SCSI_VERSION_RESERVED_91 = 0x91,
        SCSI_VERSION_RESERVED_92 = 0x92,
        SCSI_VERSION_RESERVED_93 = 0x93,
        SCSI_VERSION_RESERVED_94 = 0x94,
        SCSI_VERSION_RESERVED_95 = 0x95,
        SCSI_VERSION_RESERVED_96 = 0x96,
        SCSI_VERSION_RESERVED_97 = 0x97,
        SCSI_VERSION_RESERVED_98 = 0x98,
        SCSI_VERSION_RESERVED_99 = 0x99,
        SCSI_VERSION_RESERVED_9A = 0x9A,
        SCSI_VERSION_RESERVED_9B = 0x9B,
        SCSI_VERSION_RESERVED_9C = 0x9C,
        SCSI_VERSION_RESERVED_9D = 0x9D,
        SCSI_VERSION_RESERVED_9E = 0x9E,
        SCSI_VERSION_RESERVED_9F = 0x9F,
        SCSI_VERSION_RESERVED_A0 = 0xA0,
        SCSI_VERSION_RESERVED_A1 = 0xA1,
        SCSI_VERSION_RESERVED_A2 = 0xA2,
        SCSI_VERSION_RESERVED_A3 = 0xA3,
        SCSI_VERSION_RESERVED_A4 = 0xA4,
        SCSI_VERSION_RESERVED_A5 = 0xA5,
        SCSI_VERSION_RESERVED_A6 = 0xA6,
        SCSI_VERSION_RESERVED_A7 = 0xA7,
        SCSI_VERSION_RESERVED_A8 = 0xA8,
        SCSI_VERSION_RESERVED_A9 = 0xA9,
        SCSI_VERSION_RESERVED_AA = 0xAA,
        SCSI_VERSION_RESERVED_AB = 0xAB,
        SCSI_VERSION_RESERVED_AC = 0xAC,
        SCSI_VERSION_RESERVED_AD = 0xAD,
        SCSI_VERSION_RESERVED_AE = 0xAE,
        SCSI_VERSION_RESERVED_AF = 0xAF,
        SCSI_VERSION_RESERVED_B0 = 0xB0,
        SCSI_VERSION_RESERVED_B1 = 0xB1,
        SCSI_VERSION_RESERVED_B2 = 0xB2,
        SCSI_VERSION_RESERVED_B3 = 0xB3,
        SCSI_VERSION_RESERVED_B4 = 0xB4,
        SCSI_VERSION_RESERVED_B5 = 0xB5,
        SCSI_VERSION_RESERVED_B6 = 0xB6,
        SCSI_VERSION_RESERVED_B7 = 0xB7,
        SCSI_VERSION_RESERVED_B8 = 0xB8,
        SCSI_VERSION_RESERVED_B9 = 0xB9,
        SCSI_VERSION_RESERVED_BA = 0xBA,
        SCSI_VERSION_RESERVED_BB = 0xBB,
        SCSI_VERSION_RESERVED_BC = 0xBC,
        SCSI_VERSION_RESERVED_BD = 0xBD,
        SCSI_VERSION_RESERVED_BE = 0xBE,
        SCSI_VERSION_RESERVED_BF = 0xBF,
        SCSI_VERSION_RESERVED_C0 = 0xC0,
        SCSI_VERSION_RESERVED_C1 = 0xC1,
        SCSI_VERSION_RESERVED_C2 = 0xC2,
        SCSI_VERSION_RESERVED_C3 = 0xC3,
        SCSI_VERSION_RESERVED_C4 = 0xC4,
        SCSI_VERSION_RESERVED_C5 = 0xC5,
        SCSI_VERSION_RESERVED_C6 = 0xC6,
        SCSI_VERSION_RESERVED_C7 = 0xC7,
        SCSI_VERSION_RESERVED_C8 = 0xC8,
        SCSI_VERSION_RESERVED_C9 = 0xC9,
        SCSI_VERSION_RESERVED_CA = 0xCA,
        SCSI_VERSION_RESERVED_CB = 0xCB,
        SCSI_VERSION_RESERVED_CC = 0xCC,
        SCSI_VERSION_RESERVED_CD = 0xCD,
        SCSI_VERSION_RESERVED_CE = 0xCE,
        SCSI_VERSION_RESERVED_CF = 0xCF,
        SCSI_VERSION_RESERVED_D0 = 0xD0,
        SCSI_VERSION_RESERVED_D1 = 0xD1,
        SCSI_VERSION_RESERVED_D2 = 0xD2,
        SCSI_VERSION_RESERVED_D3 = 0xD3,
        SCSI_VERSION_RESERVED_D4 = 0xD4,
        SCSI_VERSION_RESERVED_D5 = 0xD5,
        SCSI_VERSION_RESERVED_D6 = 0xD6,
        SCSI_VERSION_RESERVED_D7 = 0xD7,
        SCSI_VERSION_RESERVED_D8 = 0xD8,
        SCSI_VERSION_RESERVED_D9 = 0xD9,
        SCSI_VERSION_RESERVED_DA = 0xDA,
        SCSI_VERSION_RESERVED_DB = 0xDB,
        SCSI_VERSION_RESERVED_DC = 0xDC,
        SCSI_VERSION_RESERVED_DD = 0xDD,
        SCSI_VERSION_RESERVED_DE = 0xDE,
        SCSI_VERSION_RESERVED_DF = 0xDF,
        SCSI_VERSION_RESERVED_E0 = 0xE0,
        SCSI_VERSION_RESERVED_E1 = 0xE1,
        SCSI_VERSION_RESERVED_E2 = 0xE2,
        SCSI_VERSION_RESERVED_E3 = 0xE3,
        SCSI_VERSION_RESERVED_E4 = 0xE4,
        SCSI_VERSION_RESERVED_E5 = 0xE5,
        SCSI_VERSION_RESERVED_E6 = 0xE6,
        SCSI_VERSION_RESERVED_E7 = 0xE7,
        SCSI_VERSION_RESERVED_E8 = 0xE8,
        SCSI_VERSION_RESERVED_E9 = 0xE9,
        SCSI_VERSION_RESERVED_EA = 0xEA,
        SCSI_VERSION_RESERVED_EB = 0xEB,
        SCSI_VERSION_RESERVED_EC = 0xEC,
        SCSI_VERSION_RESERVED_ED = 0xED,
        SCSI_VERSION_RESERVED_EE = 0xEE,
        SCSI_VERSION_RESERVED_EF = 0xEF,
        SCSI_VERSION_RESERVED_F0 = 0xF0,
        SCSI_VERSION_RESERVED_F1 = 0xF1,
        SCSI_VERSION_RESERVED_F2 = 0xF2,
        SCSI_VERSION_RESERVED_F3 = 0xF3,
        SCSI_VERSION_RESERVED_F4 = 0xF4,
        SCSI_VERSION_RESERVED_F5 = 0xF5,
        SCSI_VERSION_RESERVED_F6 = 0xF6,
        SCSI_VERSION_RESERVED_F7 = 0xF7,
        SCSI_VERSION_RESERVED_F8 = 0xF8,
        SCSI_VERSION_RESERVED_F9 = 0xF9,
        SCSI_VERSION_RESERVED_FA = 0xFA,
        SCSI_VERSION_RESERVED_FB = 0xFB,
        SCSI_VERSION_RESERVED_FC = 0xFC,
        SCSI_VERSION_RESERVED_FD = 0xFD,
        SCSI_VERSION_RESERVED_FE = 0xFE,
        SCSI_VERSION_RESERVED_FF = 0xFF
    } eSCSIVersion;

    //! \brief Get the SCSI version from raw inquiry data.
    //! \details This extracts the SCSI version field from the raw inquiry data and sets it to a value
    //! in the eSCSIVersion enumeration. If the device is an older SCSI/SCSI-2 device, it maps the
    //! ISO/IEC|ECMA|ANSI bitfield to the most appropriate SCSI version in the eSCSIVersion enumeration.
    //! The goal is to keep version comparisons simple and easy to implement without handling these
    //! odd and deprecated bitfield representations.
    //! \note Most raw enum values match the value you will see in the T10 standards exactly, so a raw
    //! enum to int comparison should largely work. As mentioned above, only the old bitfield style
    //! representation that set values like 80h or 81h, etc are mapped to the closest SCSI (ansi) version
    //! and are not represented in the enum.
    //! \param[in] inquiryData Pointer to the raw inquiry data buffer.
    //! \param[in] inquiryDataLen Length of the inquiry data buffer.
    //! \return The SCSI version as an eSCSIVersion enumeration value.
    M_PARAM_RO_SIZE(1, 2)
    M_NONNULL_IF_NONZERO_SIZE(1, 2)
    OPENSEA_TRANSPORT_API eSCSIVersion get_SCSI_Version_From_Raw_Inquiry(const uint8_t * M_NULLABLE inquiryData, size_t inquiryDataLen);

    typedef enum eCDBLenEnum
    {
        CDB_LEN_NOT_SET = 0,
        CDB_LEN_6       = 6,
        CDB_LEN_10      = 10,
        CDB_LEN_12      = 12,
        CDB_LEN_16      = 16,
        CDB_LEN_32      = 32,
        // NOTE: Variable length CDBs range between 12 and 260 bytes in length
        CDB_LEN_MAX = 260, // See SAM6. 260 is the defined maximum length.
        CDB_LEN_UNKNOWN
    } eCDBLen;

    // Defined in SPC standards. If a vendor uses an operation code for a vendor unique
    // purpose, all bets are off.
    static M_INLINE eCDBLen get_CDB_Len_From_Operation_Code(uint8_t operationCode)
    {
        eCDBLen len = CDB_LEN_UNKNOWN;
        if (operationCode <= 0x1F)
        {
            len = CDB_LEN_6;
        }
        else if (operationCode >= 0x20 && operationCode <= 0x5F)
        {
            len = CDB_LEN_10;
        }
        else if (operationCode >= 0x80 && operationCode <= 0x9F)
        {
            len = CDB_LEN_12;
        }
        else if (operationCode >= 0xA0 && operationCode <= 0xBF)
        {
            len = CDB_LEN_16;
        }
        // 60h - 7Dh are reserved
        // 7E and 7F are variable length but commonly 32B at this time. Can possible add a lookup based on service
        // action C0h - FFh are vendor unique.
        return len;
    }

    //! \brief This is a bit mask to use to remove the "valid" bit in fixed format so that looking at the
    //! format field alone, it directly matches the SPC family of specifications.
    #define SENSE_DATA_FORMAT_MASK (0x7F)

    typedef enum eSenseFormatEnum
    {
        SCSI_SENSE_NO_SENSE_DATA   = 0,
        // SPC marks 0 - 6F as reserved. In SCSI and SASI these were used for vendor unique error formats.
        SCSI_SENSE_CUR_INFO_FIXED     = 0x70,
        SCSI_SENSE_DEFER_ERR_FIXED    = 0x71,
        SCSI_SENSE_CUR_INFO_DESC      = 0x72,
        SCSI_SENSE_DEFER_ERR_DESC     = 0x73,
        SCSI_SENSE_RESERVED_74H       = 0x74,
        SCSI_SENSE_RESERVED_75H       = 0x75,
        SCSI_SENSE_RESERVED_76H       = 0x76,
        SCSI_SENSE_RESERVED_77H       = 0x77,
        SCSI_SENSE_RESERVED_78H       = 0x78,
        SCSI_SENSE_RESERVED_79H       = 0x79,
        SCSI_SENSE_RESERVED_7AH       = 0x7A,
        SCSI_SENSE_RESERVED_7BH       = 0x7B,
        SCSI_SENSE_RESERVED_7CH       = 0x7C,
        SCSI_SENSE_RESERVED_7DH       = 0x7D,
        SCSI_SENSE_RESERVED_7EH       = 0x7E,
        SCSI_SENSE_VENDOR_SPECIFIC    = 0x7F,
    } eSenseFormat;

    typedef enum eSenseKeyValuesEnum
    {
        SENSE_KEY_NO_ERROR        = 0x00,
        SENSE_KEY_RECOVERED_ERROR = 0x01,
        SENSE_KEY_NOT_READY       = 0x02,
        SENSE_KEY_MEDIUM_ERROR    = 0x03,
        SENSE_KEY_HARDWARE_ERROR  = 0x04,
        SENSE_KEY_ILLEGAL_REQUEST = 0x05,
        SENSE_KEY_UNIT_ATTENTION  = 0x06,
        SENSE_KEY_DATA_PROTECT    = 0x07,
        SENSE_KEY_BLANK_CHECK     = 0x08,
        SENSE_KEY_VENDOR_SPECIFIC = 0x09,
        SENSE_KEY_COPY_ABORTED    = 0x0A,
        SENSE_KEY_ABORTED_COMMAND = 0x0B,
        SENSE_KEY_EQUAL =
            0x0C, // scsi and scsi 2 defined this as "EQUAL" to say a "search data" command found an equal comparison.
        SENSE_KEY_RESERVED        = 0x0C, // marked obsolete in SPC3 and reserved in later standards
        SENSE_KEY_VOLUME_OVERFLOW = 0x0D,
        SENSE_KEY_MISCOMPARE      = 0x0E,
        SENSE_KEY_COMPLETED       = 0x0F
    } eSenseKeyValues;

    typedef enum eSenseDescriptorTypeEnum
    {
        SENSE_DESCRIPTOR_INFORMATION                        = 0x00,
        SENSE_DESCRIPTOR_COMMAND_SPECIFIC_INFORMATION       = 0x01,
        SENSE_DESCRIPTOR_SENSE_KEY_SPECIFIC                 = 0x02,
        SENSE_DESCRIPTOR_FIELD_REPLACEABLE_UNIT             = 0x03,
        SENSE_DESCRIPTOR_STREAM_COMMANDS                    = 0x04,
        SENSE_DESCRIPTOR_BLOCK_COMMANDS                     = 0x05,
        SENSE_DESCRIPTOR_OSD_OBJECT_IDENTIFICATION          = 0x06,
        SENSE_DESCRIPTOR_OSD_RESPONSE_INTEGRITY_CHECK_VALUE = 0x07,
        SENSE_DESCRIPTOR_OSD_ATTRIBUTE_IDENTIFICATION       = 0x08,
        SENSE_DESCRIPTOR_ATA_STATUS_RETURN                  = 0x09,
        SENSE_DESCRIPTOR_ANOTHER_PROGRESS_INDICATION        = 0x0A,
        SENSE_DESCRIPTOR_USER_DATA_SEGMENT_REFERRAL         = 0x0B,
        SENSE_DESCRIPTOR_FORWAREDED_SENSE_DATA              = 0x0C, // obsolete. Typo fixed in enum value below this one
        SENSE_DESCRIPTOR_FORWARDED_SENSE_DATA               = 0x0C,
        SENSE_DESCRIPTOR_DIRECT_ACCESS_BLOCK_DEVICE         = 0x0D,
        SENSE_DESCRIPTOR_DEVICE_DESIGNATION                 = 0x0E,
        SENSE_DESCRIPTOR_MICROCODE_ACTIVATION               = 0x0F,
        // 0x10 - 0x7F are reserved
        // 0x80 - 0xFF are vendor specific
    } eSenseDescriptorType;

#define SCSI_PROGRESS_INDICATOR_DIVISOR    UINT32_C(65536)
#define SCSI_PROGRESS_INDICATOR_MULTIPLIER UINT32_C(100)

    static M_INLINE uint32_t get_SCSI_Progress_Indicator_Percent(uint16_t progressIndicator)
    {
        return (M_STATIC_CAST(uint32_t, progressIndicator) * SCSI_PROGRESS_INDICATOR_MULTIPLIER) /
               SCSI_PROGRESS_INDICATOR_DIVISOR;
    }

#define SCSI_PROGRESS_INDICATOR_DIVISOR_D    (65536.0)
#define SCSI_PROGRESS_INDICATOR_MULTIPLIER_D (100.0)
    static M_INLINE double get_SCSI_Progress_Indicator_PercentD(uint16_t progressIndicator)
    {
        return (M_STATIC_CAST(double, progressIndicator) * SCSI_PROGRESS_INDICATOR_MULTIPLIER_D) /
               SCSI_PROGRESS_INDICATOR_DIVISOR_D;
    }

#define SCSI_SENSE_INFO_VALID_BIT_SET    (0x80)

#define SCSI_SENSE_ADDT_LEN_INDEX        (7)
#define SCSI_DESC_FORMAT_DESC_INDEX      (8)
#define SCSI_DESC_FORMAT_DESC_LEN        (9)
#define SCSI_SENSE_INFO_FIELD_MSB_INDEX  (3)
#define SCSI_FIXED_FORMAT_CMD_INFO_INDEX (8)

#define SCSI_MAX_21_LBA                  UINT32_C(0x001FFFFF) // read/write 6byte commands
#define SCSI_MAX_32_LBA                  UINT32_MAX
#define SCSI_MAX_64_LBA                  UINT64_MAX

    typedef enum eSenseKeySpecificTypeEnum
    {
        SENSE_KEY_SPECIFIC_UNKNOWN,
        SENSE_KEY_SPECIFIC_FIELD_POINTER,
        SENSE_KEY_SPECIFIC_ACTUAL_RETRY_COUNT,
        SENSE_KEY_SPECIFIC_PROGRESS_INDICATION,
        SENSE_KEY_SPECIFIC_SEGMENT_POINTER,
        SENSE_KEY_SPECIFIC_UNIT_ATTENTION_CONDITION_QUEUE_OVERFLOW
    } eSenseKeySpecificType;

    typedef struct s_senseKeySpecificFieldPointer
    {
        bool     cdbOrData; // true = cdb, false = data
        bool     bitPointerValid;
        uint8_t  bitPointer;
        uint16_t fieldPointer;
    } senseKeySpecificFieldPointer;

    typedef struct s_senseKeySpecificActualRetryCount
    {
        uint16_t actualRetryCount;
    } senseKeySpecificActualRetryCount;

    typedef struct s_senseKeySpecificProgressIndication
    {
        uint16_t progressIndication;
    } senseKeySpecificProgressIndication;

    typedef struct s_senseKeySpecificSegmentPointer
    {
        bool     segmentDescriptor;
        bool     bitPointerValid;
        uint8_t  bitPointer;
        uint16_t fieldPointer;
    } senseKeySpecificSegmentPointer;

    typedef struct s_senseKeySpecificUnitAttentionQueueOverflow
    {
        bool overflow;
    } senseKeySpecificUnitAttentionQueueOverflow;

    typedef struct s_senseKeySpecific
    {
        bool senseKeySpecificValid; // Will be set when the sense data contains sense key specific information
        eSenseKeySpecificType type; // use this to parse the correct structure from the union below.
        union
        {
            uint8_t                                    unknownDataType[3];
            senseKeySpecificFieldPointer               field;
            senseKeySpecificActualRetryCount           retryCount;
            senseKeySpecificProgressIndication         progress;
            senseKeySpecificSegmentPointer             segment;
            senseKeySpecificUnitAttentionQueueOverflow unitAttention;
        };
    } senseKeySpecific, *ptrSenseKeySpecific;

    // \struct scsiStatus
    // \param senseKey
    // \param acq
    // \param ascq
    typedef struct s_scsiStatus
    {
        uint8_t format;
        uint8_t senseKey;
        uint8_t asc;
        uint8_t ascq;
        uint8_t fru;
    } scsiStatus;

#define MAX_PROGRESS_INDICATION_DESCRIPTORS  UINT8_C(32)
#define MAX_FORWARDED_SENSE_DATA_DESCRIPTORS UINT8_C(2)

    typedef struct s_senseDataFields
    {
        bool validStructure; // Set to true if the rest of this structure was able to be parsed/filled in. This will
                             // only be false if we do not get 70h - 73h response codes
        bool fixedFormat; // This will tell you if some fields, like information and command-specific information, are
                          // limited to 32bits or not
        bool       deferredError;   // Set to true for response codes 71h & 73h
        scsiStatus scsiStatusCodes; // sense key, asc, ascq, fru
        bool senseDataOverflow; // gets set if the sense buffer is not big enough to return all necessary fields of the
                                // sense data. Request sense command is needed to get all the data.
        bool valid;             // valid bit. Used to know when the information field contains valid information
        bool filemark;          // filemark bit is set (stream commands)
        bool endOfMedia;        // end of media bit is set (stream commands)
        bool illegalLengthIndication; // illegal length indicator bit is set (stream commands or read/write long SBC
                                      // commands)
        union
        {
            uint32_t fixedInformation;
            uint64_t descriptorInformation;
        };
        union
        {
            uint32_t fixedCommandSpecificInformation;
            uint64_t descriptorCommandSpecificInformation;
        };
        senseKeySpecific senseKeySpecificInformation;
        // bools below can be used to know if other fields that are only available in some cases/commands are found.
        // If so, the caller can interpret these themselves.
        // We'll supply the offset in the sense data for them.
        // The offset myst be > 7 to be valid.
        uint8_t osdObjectIdentificationDescriptorOffset;
        uint8_t osdResponseIntegrityCheckValueDescriptorOffset;
        uint8_t osdAttributeIdentificationDescriptorOffset;
        struct s_ataStatusReturnDescriptor
        {
            bool    valid; // must be set for this data to be valid. Means we found this in the sense data.
            bool    extend;
            uint8_t error;
            uint8_t sectorCountExt;
            uint8_t sectorCount;
            uint8_t lbaLowExt;
            uint8_t lbaLow;
            uint8_t lbaMidExt;
            uint8_t lbaMid;
            uint8_t lbaHiExt;
            uint8_t lbaHi;
            uint8_t device;
            uint8_t status;
        } ataStatusReturnDescriptor;
        uint8_t anotherProgressIndicationDescriptorOffset[MAX_PROGRESS_INDICATION_DESCRIPTORS];
        uint8_t userDataSegmentReferralDescriptorOffset;
        uint8_t forwardedSenseDataDescriptorOffset[MAX_FORWARDED_SENSE_DATA_DESCRIPTORS];
        uint8_t deviceDesignationDescriptorOffset;
        struct s_microCodeActivation
        {
            bool     valid;
            uint16_t microcodeActivationTimeSeconds;
        } microCodeActivation;
        // This will be set to true for any descriptors that could not be parsed (vendor unique or not part of the above
        // output) or if the additional sense bytes field of fixed format is non-zero If this happens, the caller should
        // check the sense data buffer themselves for the additional data that they could find useful
        bool    additionalDataAvailable;
        uint8_t additionalDataOffset; // if bool above is set, then this will be set to the offset of the additional
                                      // data that couldn't be parsed
    } senseDataFields;

    typedef senseDataFields*       ptrSenseDataFields;
    typedef const senseDataFields* constPtrSenseDataFields;

    static M_INLINE void safe_free_sensefields(senseDataFields* M_NULLABLE* M_NULLABLE sensefields)
    {
        safe_free_core(M_REINTERPRET_CAST(void**, sensefields));
    }

// \struct ScsiIoCtx
// \param device file descriptor
// \param cdb SCSI Command block to send
// \param cdbLength length of the particular cdb being sent
// \param direction is it XFER_DATA_IN (from the drive) XFER_DATA_OUT (to the device)
// \param pdata pointer to the user data to be read/written
// \param dataLength length of the data to be read/written
// \param psense
// \param senseDataSize
// \param timeout
// \param verbose will print some more debug info.
// \param returnStatus return status of the scsi
// \param rtfrs will contain the ATA return tfrs, when requested.
#define SCSI_IO_CTX_MAX_CDB_LEN 64
    typedef struct s_ScsiIoCtx
    {
        tDevice* M_NONNULL     device;
        uint8_t                cdb[SCSI_IO_CTX_MAX_CDB_LEN]; // 64 just so if we ever get there.
        uint8_t                cdbLength;
        eDataTransferDirection direction;
        uint32_t               dataLength;
        M_SIZED_BY_OR_NULL(dataLength) uint8_t* M_NULLABLE pdata;
        uint32_t senseDataSize; // should be reduced to uint8 in the future as sense data maxes at 252Bytes
        M_SIZED_BY_OR_NULL(senseDataSize) uint8_t* M_NULLABLE psense;
        uint32_t                          timeout; // seconds
        uint8_t                           verbose;
        scsiStatus                        returnStatus;
        ataPassthroughCommand* M_NULLABLE pAtaCmdOpts;
        bool                              isSoftReset;
        bool                              isHardReset;
        bool                              fwdlFirstSegment;
        bool                              fwdlLastSegment;
    } ScsiIoCtx;

#define OPERATION_CODE (0)

    enum eCDBOffsets
    {
        CDB_OPERATION_CODE = 0,
        CDB_1              = 1,
        CDBVAR_CONTROL     = 1,
        CDB32_CONTROL      = 1,
        CDB_2              = 2,
        CDB_3              = 3,
        CDB_4              = 4,
        CDB_5              = 5,
        CDB6_CONTROL       = 5,
        CDB_6              = 6,
        CDB_7              = 7,
        CDB_8              = 8,
        CDB_9              = 9,
        CDB10_CONTROL      = 9,
        CDB_10             = 10,
        CDB_11             = 11,
        CDB12_CONTROL      = 11,
        CDB_12             = 12,
        CDB_13             = 13,
        CDB_14             = 14,
        CDB_15             = 15,
        CDB16_CONTROL      = 15,
        CDB_16             = 16,
        CDB_17             = 17,
        CDB_18             = 18,
        CDB_19             = 19,
        CDB_20             = 20,
        CDB_21             = 21,
        CDB_22             = 22,
        CDB_23             = 23,
        CDB_24             = 24,
        CDB_25             = 25,
        CDB_26             = 26,
        CDB_27             = 27,
        CDB_28             = 28,
        CDB_29             = 29,
        CDB_30             = 30,
        CDB_31             = 31,
        CDB_32             = 32
        // NOTE: Stopping at 32B since that is highest we've seen so far -TJE
    };

#define SCSI_REQUEST_SENSE_DESC_BIT_SET (0x01)

#define SCSI_CTDP_BIT_SET               (0x02)

    typedef enum eScsiSanitizeFeatureEnum
    {
        SCSI_SANITIZE_OVERWRITE           = 0x01,
        SCSI_SANITIZE_BLOCK_ERASE         = 0x02,
        SCSI_SANITIZE_CRYPTOGRAPHIC_ERASE = 0x03,
        SCSI_SANITIZE_EXIT_FAILURE_MODE   = 0x1F
    } eScsiSanitizeFeature;

    typedef enum eScsiSanitizeOverwriteTestEnum
    {
        SANITIZE_OVERWRITE_NO_CHANGES = 0x00,
        SANITIZE_OVERWRITE_VENDOR1    = 0x01,
        SANITIZE_OVERWRITE_VENDOR2    = 0x02,
        SANITIZE_OVERWRITE_VENDOR3    = 0x03
    } eScsiSanitizeOverwriteTest;

    typedef enum eReadBufferModeEnum
    {
        SCSI_RB_COMBINED_HEADER_AND_DATA                                = 0x00, // obsolete (see SPC or SCSI2)
        SCSI_RB_VENDOR_SPECIFIC                                         = 0x01,
        SCSI_RB_DATA                                                    = 0x02,
        SCSI_RB_DESCRIPTOR                                              = 0x03,
        SCSI_RB_READ_DATA_FROM_ECHO_BUFFER                              = 0x0A,
        SCSI_RB_ECHO_BUFFER_DESCRIPTOR                                  = 0x0B,
        SCSI_RB_READ_MICROCODE_STATUS                                   = 0x0F,
        SCSI_RB_ENABLE_EXPANDER_COMMUNICATIONS_PROTOCOL_AND_ECHO_BUFFER = 0x1A, // obsolete (See SPC3)
        SCSI_RB_ERROR_HISTORY                                           = 0x1C,
    } eReadBufferMode;

    // Buffer ID's 0x00 - 0x03
    typedef enum eReadBufErrHistModeSpecificEnum
    {
        RD_BUF_ERR_HIST_MS_SNAPSHOT_VENDOR_SPECIFIC = 0x00,
        RD_BUF_ERR_HIST_MS_SNAPSHOT_INTERNAL_STATUS = 0x01
        // All others are reserved
    } eReadBufErrHistModeSpecific;

    typedef enum eWriteBufferModeEnum
    {
        SCSI_WB_COMBINED_HEADER_AND_DATA                                = 0x00, // obsolete (see SPC or SCSI2)
        SCSI_WB_VENDOR_SPECIFIC                                         = 0x01,
        SCSI_WB_DATA                                                    = 0x02,
        SCSI_WB_RESERVED                                                = 0x03,
        SCSI_WB_DL_MICROCODE_TEMP_ACTIVATE                              = 0x04,
        SCSI_WB_DL_MICROCODE_SAVE_ACTIVATE                              = 0x05,
        SCSI_WB_DL_MICROCODE_OFFSETS_ACTIVATE                           = 0x06,
        SCSI_WB_DL_MICROCODE_OFFSETS_SAVE_ACTIVATE                      = 0x07,
        SCSI_WB_WRITE_DATA_TO_ECHO_BUFFER                               = 0x0A,
        SCSI_WB_DL_MICROCODE_OFFSETS_SAVE_SELECT_ACTIVATE_DEFER         = 0x0D,
        SCSI_WB_DL_MICROCODE_OFFSETS_SAVE_DEFER                         = 0x0E,
        SCSI_WB_ACTIVATE_DEFERRED_MICROCODE                             = 0x0F,
        SCSI_WB_ENABLE_EXPANDER_COMMUNICATIONS_PROTOCOL_AND_ECHO_BUFFER = 0x1A, // obsolete (see SPC2)
        SCSI_WB_DISABLE_EXPANDER_COMMUNICATIONS_PROTOCOL                = 0x1B, // obsolete (see SPC2)
        SCSI_WB_DOWNLOAD_APPLICATION_CLIENT_ERROR_HISTORY               = 0x1C,
    } eWriteBufferMode;

#define SCSI_ERROR_HISTORY_HEADER_LEN    UINT32_C(32)
#define SCSI_ERROR_HISTORY_DIR_ENTRY_LEN UINT32_C(8)

    typedef enum eScsiErrorHistoryBufferIDsEnum
    {
        SCSI_ERR_HIS_BUF_DIRECTORY                             = 0x00,
        SCSI_ERR_HIS_BUF_DIRECTORY_CREATE_SNAPSHOT             = 0x01,
        SCSI_ERR_HIS_BUF_DIRECTORY_NEW_IT_NEXUS                = 0x02,
        SCSI_ERR_HIS_BUF_DIRECTORY_NEW_IT_NEXUS_CREAT_SNAPSHOT = 0x03,
        // All buffer ID's between 0x10 and 0xEF are vendor specific
        SCSI_ERR_HIS_BUF_CLEAR_ERR_HIST_IT_NEXUS                   = 0xFE,
        SCSI_ERR_HIS_BUF_CLEAR_ERR_HIST_IT_NEXUS_RELEASE_SNAPSHOTS = 0xFF
    } ScsiErrorHistoryBuffer;

    typedef enum ePersistentReserveInServiceActionsEnum
    {
        SCSI_PERSISTENT_RESERVE_IN_READ_KEYS           = 0, // SPC
        SCSI_PERSISTENT_RESERVE_IN_READ_RESERVATION    = 1, // SPC
        SCSI_PERSISTENT_RESERVE_IN_REPORT_CAPABILITIES = 2, // SPC3
        SCSI_PERSISTENT_RESERVE_IN_READ_FULL_STATUS    = 3, // SPC3
    } ePersistentReserveInServiceActions;

    typedef enum ePersistentReserveOutServiceActionsEnum
    {
        SCSI_PERSISTENT_RESERVE_OUT_REGISTER                         = 0, // SPC
        SCSI_PERSISTENT_RESERVE_OUT_RESERVE                          = 1, // SPC
        SCSI_PERSISTENT_RESERVE_OUT_RELEASE                          = 2, // SPC
        SCSI_PERSISTENT_RESERVE_OUT_CLEAR                            = 3, // SPC
        SCSI_PERSISTENT_RESERVE_OUT_PREEMPT                          = 4, // SPC
        SCSI_PERSISTENT_RESERVE_OUT_PREEMPT_AND_ABORT                = 5, // SPC
        SCSI_PERSISTENT_RESERVE_OUT_REGISTER_AND_IGNORE_EXISTING_KEY = 6, // SPC2
        SCSI_PERSISTENT_RESERVE_OUT_REGISTER_AND_MOVE                = 7, // SPC3
        SCSI_PERSISTENT_RESERVE_OUT_REPLACE_LOST_RESERVATION         = 8, // SPC4
    } ePersistentReserveOutServiceActions;

    typedef enum eVerifyByteCheckEnum
    {
        SCSI_VERIFY_NODATA         = 0, // standard verify command without data comparison
        SCSI_VERIFY_LOGICAL_BLOCKS = 1,
        SCSI_VERIFY_RESERVED = 2, // SBC originally had this as blank check, but assume this was not supported since it
                                  // changed to reserved in the next revision
        SCSI_VERIFY_SINGLE_BLOCK = 3 // send single logical block to compare to multiple blocks
    } eVerifyByteCheck;

    // some of these commands have something like _CMD in the name or a missing underscore in order
    // to avoid conflict with a system header somewhere in linux or windows. - TJE
    typedef enum ScsiCmdsEnum
    {
        ACCESS_CONTROL_IN            = 0x86,
        ACCESS_CONTROL_OUT           = 0x87,
        ATA_PASS_THROUGH_12          = 0xA1,
        ATA_PASS_THROUGH_16          = 0x85,
        COMPARE_AND_WRITE            = 0x89,
        EXTENDED_COPY                = 0x83,
        SCSI_FORMAT_UNIT_CMD         = 0x04,
        SCSI_FORMAT_WITH_PRESET_CMD  = 0x38,
        CHANGE_ALIASES_CMD           = 0xA4,
        GET_LBA_STATUS               = 0x9E,
        INQUIRY_CMD                  = 0x12,
        LOG_SELECT_CMD               = 0x4C,
        LOG_SENSE_CMD                = 0x4D,
        MAINTENANCE_IN_CMD           = 0xA3,
        MAINTENANCE_OUT_CMD          = 0xA4,
        MODE_SELECT_6_CMD            = 0x15,
        MODE_SELECT10                = 0x55,
        MODE_SENSE_6_CMD             = 0x1A,
        MODE_SENSE10                 = 0x5A,
        ORWRITE_16                   = 0x8B,
        ORWRITE_32                   = 0x7F,
        PERSISTENT_RESERVE_IN_CMD    = 0x5E,
        PERSISTENT_RESERVE_OUT_CMD   = 0x5F,
        POPULATE_TOKEN               = 0x83,
        PRE_FETCH_10                 = 0x34,
        PRE_FETCH_16                 = 0x90,
        PREVENT_ALLOW_MEDIUM_REMOVAL = 0x1E,
        READ6                        = 0x08,
        READ10                       = 0x28,
        READ12                       = 0xA8,
        READ16                       = 0x88,
        READ32                       = 0x7F,
        READ_ATTRIBUTE               = 0x8C,
        READ_BUFFER_CMD              = 0x3C,
        READ_BUFFER_16_CMD           = 0x9B,
        READ_CAPACITY_10             = 0x25,
        READ_CAPACITY_16             = 0x9E,
        READ_DEFECT_DATA_10_CMD      = 0x37,
        READ_DEFECT_DATA_12_CMD      = 0xB7,
        READ_LONG_10                 = 0x3E,
        READ_LONG_16                 = 0x9E,
        READ_MEDIA_SERIAL_NUMBER     = 0xAB,
        REASSIGN_BLOCKS_6 =
            0x07, // I added the _6 to the name because it conflicts with a windows structure definition - TJE
        RECEIVE_COPY_RESULTS                   = 0x84,
        RECEIVE_DIAGNOSTIC_RESULTS             = 0x1C,
        RECEIVE_ROD_TOKEN_INFORMATION          = 0x84,
        REDUNDANCY_GROUP_IN                    = 0xBA,
        REDUNDANCY_GROUP_OUT                   = 0xBB,
        REMOVE_I_T_NEXUS                       = 0xA4,
        REPORT_REFERRALS                       = 0x9E,
        REPORT_ALIASES_CMD                     = 0xA3,
        REPORT_IDENTIFYING_INFORMATION         = 0xA3,
        REPORT_LUNS_CMD                        = 0xA0,
        REPORT_PRIORITY_CMD                    = 0xA3,
        REPORT_SUPPORTED_OPERATION_CODES_CMD   = 0xA3,
        REPORT_SUPPORTED_TASK_MANAGEMENT_FUNCS = 0xA3,
        REPORT_TARGET_PORT_GROUPS_CMD          = 0xA3,
        REQUEST_SENSE_CMD                      = 0x03,
        REZERO_UNIT_CMD                        = 0x01,
        SANITIZE_CMD                           = 0x48,
        SECURITY_PROTOCOL_IN                   = 0xA2,
        SECURITY_PROTOCOL_OUT                  = 0xB5,
        SEND_DIAGNOSTIC_CMD                    = 0x1D,
        SET_IDENTIFYING_INFORMATION            = 0xA4,
        SET_PRIORITY_CMD                       = 0xA4,
        SET_TARGET_PORT_GROUPS_CMD             = 0xA4,
        SET_TIMESTAMP_CMD                      = 0xA4,
        SPARE_IN                               = 0xBC,
        SPARE_OUT                              = 0xBD,
        START_STOP_UNIT_CMD                    = 0x1B,
        SYNCHRONIZE_CACHE_10                   = 0x35,
        SYNCHRONIZE_CACHE_16_CMD               = 0x91,
        TEST_UNIT_READY_CMD                    = 0x00,
        UNMAP_CMD                              = 0x42,
        VERIFY10                               = 0x2F,
        VERIFY12                               = 0xAF,
        VERIFY16                               = 0x8F,
        VERIFY32                               = 0x7F,
        VOLUME_SET_IN                          = 0xBE,
        VOLUME_SET_OUT                         = 0xBF,
        WRITE6                                 = 0x0A,
        WRITE10                                = 0x2A,
        WRITE12                                = 0xAA,
        WRITE16                                = 0x8A,
        WRITE32                                = 0x7F,
        WRITE_AND_VERIFY_10                    = 0x2E,
        WRITE_AND_VERIFY_12                    = 0xAE,
        WRITE_AND_VERIFY_16                    = 0x8E,
        WRITE_AND_VERIFY_32                    = 0x7F,
        WRITE_ATTRIBUTE_CMD                    = 0x8D,
        WRITE_BUFFER_CMD                       = 0x3B,
        WRITE_BUFFER_16_CMD                    = 0x96,
        WRITE_LONG_10_CMD                      = 0x3F,
        WRITE_LONG_16_CMD                      = 0x9F,
        WRITE_SAME_10_CMD                      = 0x41,
        WRITE_SAME_16_CMD                      = 0x93,
        WRITE_SAME_32_CMD                      = 0x7F,
        WRITE_USING_TOKEN                      = 0x83,
        XDWRITEREAD_10                         = 0x53,
        XDWRITEREAD_32                         = 0x7F,
        XPWRITE_10                             = 0x51,
        XPWRITE_32                             = 0x7F,
        ZONE_MANAGEMENT_OUT                    = 0x94,
        ZONE_MANAGEMENT_IN                     = 0x95,
    } eScsiCmds;

    typedef enum eScsiVpdPagesEnum
    {
        SUPPORTED_VPD_PAGES = 0x00,
        STANDARD_INQUIRY    = 0x00,
        // 01h - 7Fh - ASCII Information
        UNIT_SERIAL_NUMBER = 0x80,
        IMPLEMENTED_OPERATING_DEFINITIONS =
            0x81, // Obsolete. Used to tell what can be sent with the change definition command (scsi 2 vs scsi 3, etc)
        ASCII_IMPLEMENTED_OPERATING_DEFINITION       = 0x82, // Obsolete
        DEVICE_IDENTIFICATION                        = 0x83,
        SOFTWARE_INTERFACE_IDENTIFICATION            = 0x84,
        MANAGEMENT_NETWORK_ADDRESSES                 = 0x85,
        EXTENDED_INQUIRY_DATA                        = 0x86,
        MODE_PAGE_POLICY                             = 0x87,
        SCSI_PORTS                                   = 0x88,
        ATA_INFORMATION                              = 0x89,
        POWER_CONDITION                              = 0x8A,
        DEVICE_CONSTITUENTS                          = 0x8B,
        CFA_PROFILE_INFORMATION                      = 0x8C,
        POWER_CONSUMPTION                            = 0x8D,
        THIRD_PARTY_COPY                             = 0x8F,
        PROTOCOL_SPECIFIC_LU_INFO                    = 0x90,
        PROTOCOL_SPECIFIC_PORT_INFO                  = 0x91,
        SCSI_FEATURE_SETS                            = 0x92,
        BLOCK_LIMITS                                 = 0xB0,
        BLOCK_DEVICE_CHARACTERISTICS                 = 0xB1,
        LOGICAL_BLOCK_PROVISIONING                   = 0xB2,
        REFERALS                                     = 0xB3,
        SUPPORTED_BLOCK_LENGTHS_AND_PROTECTION_TYPES = 0xB4,
        BLOCK_DEVICE_CHARACTERISTISCS_EXT            = 0xB5,
        ZONED_BLOCK_DEVICE_CHARACTERISTICS           = 0xB6,
        BLOCK_LIMITS_EXTENSION                       = 0xB7,
        FORMAT_PRESETS                               = 0xB8,
        CONCURRENT_POSITIONING_RANGES                = 0xB9,
        CAPACITY_PRODUCT_IDENTIFICATION_MAPPING      = 0xBA,
        // C0h - FFh are Vendor specific
    } eScsiVpdPages;

    // these enums are only for VPD pages with fixed lengths..add onto this as we need more things in here
    typedef enum eScsiVPDPageLengthsEnum
    {
        VPD_EXTENDED_INQUIRY_LEN             = 64,
        VPD_POWER_CONDITION_LEN              = 18,
        VPD_BLOCK_DEVICE_CHARACTERISTICS_LEN = 64,
        VPD_ATA_INFORMATION_LEN              = 572,
        VPD_BLOCK_LIMITS_LEN                 = 64, // length if from SBC4
        VPD_LOGICAL_BLOCK_PROVISIONING_LEN =
            8, // This is only a correct length if there are no provisioning group descriptors
        VPD_ZONED_BLOCK_DEVICE_CHARACTERISTICS_LEN = 64, // ZBC-2
    } ScsiVPDPageLengths;

    typedef enum eScsiModePageControlEnum
    {
        MPC_CURRENT_VALUES    = 0x0,
        MPC_CHANGABLE_VALUES  = 0x1, // incorrect spelling
        MPC_CHANGEABLE_VALUES = 0x1, // correct spelling
        MPC_DEFAULT_VALUES    = 0x2,
        MPC_SAVED_VALUES      = 0x3
    } eScsiModePageControl;

    typedef enum eScsiLogPageControlEnum
    {
        LPC_THRESHOLD_VALUES          = 0x0,
        LPC_CUMULATIVE_VALUES         = 0x1,
        LPC_DEFAULT_THRESHOLD_VALUES  = 0x2,
        LPC_DEFAULT_CUMULATIVE_VALUES = 0x3,
        LPC_DEFAULT_ALL_VALUES        = 0x4,
    } eScsiLogPageControl;

    typedef enum eScsiModeParametersEnum // does not do subpage codes...only page codes. Add more as needed
    {
        MP_READ_WRITE_ERROR_RECOVERY = 0x01,
        MP_DISCONNECT_RECONNECT      = 0x02,
        MP_RIGID_DISK_GEOMETRY       = 0x04, // This is long obsolete.
        MP_FLEXIBLE_DISK_GEOMETRY    = 0x05, // Long obsolete
        MP_VERIFY_ERROR_RECOVERY     = 0x07,
        MP_CACHING                   = 0x08,
        MP_PERIPHERAL_DEVICE         = 0x09, // Obsolete
        MP_CONTROL                   = 0x0A,
        MP_MEDIUM_TYPES_SUPPORTED    = 0x0B, // Obsolete
        MP_NOTCH_AND_PARTITION       = 0x0C, // Obsolete
        MP_OBS_POWER_CONDITION =
            0x0D, // Obsolete page. Named different than power condition page below. SCSI2ish only. 1A is preferred
        MP_XOR_CONTROL                    = 0x10, // Obsolete
        MP_ENCLOSURE_SERVICES_MANAGEMENT  = 0x14,
        MP_EXTENDED                       = 0x15,
        MP_EXTENDED_DEVICE_TYPE_SPECIFIC  = 0x16,
        MP_PROTOCOL_SPECIFIC_LOGICAL_UNIT = 0x18,
        MP_PROTOCOL_SPECIFIC_PORT         = 0x19,
        MP_POWER_CONDTION                 = 0x1A, // incorrect spelling
        MP_POWER_CONDITION                = 0x1A, // correct spelling
        MP_POWER_CONSUMPTION              = 0x1A,
        MP_BACKGROUND_CONTROL             = 0x1C,
        MP_INFORMATION_EXCEPTIONS_CONTROL = 0x1C,
        MP_LOGICAL_BLOCK_PROVISIONING     = 0x1C,
        MP_RETURN_ALL_PAGES               = 0x3F,
        MP_UNKNOWN_PARAMETER
    } eScsiModeParameters;

// This is for returning all subpages of a specified mode page
#define MP_SP_ALL_SUBPAGES 0xFF

    // put defined lengths in here....not all mode pages/parameters have defined lengths so only the ones that do are in
    // here This is TOTAL length, not necessarily the length field in the page
    typedef enum eScsiModeParameterLengthsEnum
    {
        MP_CONTROL_LEN                   = 12,
        MP_CONTROL_EXTENSION_LEN         = 32,
        MP_DISCONNECT_RECONNECT_LEN      = 16,
        MP_POWER_CONDITION_LEN           = 40,
        MP_POWER_CONSUMPTION_LEN         = 16,
        MP_BACKGROUND_CONTROL_LEN        = 16,
        MP_CACHING_LEN                   = 20,
        MP_INFORMATION_EXCEPTIONS_LEN    = 12,
        MP_READ_WRITE_ERROR_RECOVERY_LEN = 12,
        MP_VERIFY_ERROR_RECOVERY_LEN     = 12,
        MP_RIGID_DISK_GEOMETRY_LEN       = 24,
    } eScsiModeParameterLengths;

    typedef enum eScsiPowerConditionValuesEnum
    {
        PC_START_VALID     = 0x0, // process START and LOEJ bits
        PC_ACTIVE          = 0x1,
        PC_IDLE            = 0x2,
        PC_STANDBY         = 0x3,
        PC_SLEEP           = 0x5, // Obsolete since SBC2. Requires a reset to wake
        PC_LU_CONTROL      = 0x7,
        PC_FORCE_IDLE_0    = 0xA,
        PC_FORCE_STANDBY_0 = 0xB,
        PC_RESERVED_VALUE
    } eScsiPowerConditionValues;

    typedef enum eScsiLogPagesEnum // these are all the pages. Some may need a specific subpage to be used to access
                                   // them
    {
        LP_SUPPORTED_LOG_PAGES                            = 0x00,
        LP_SUPPORTED_LOG_PAGES_AND_SUBPAGES               = 0x00,
        LP_BUFFER_OVERRUN_UNDERRUN                        = 0x01,
        LP_WRITE_ERROR_COUNTERS                           = 0x02,
        LP_READ_ERROR_COUNTERS                            = 0x03,
        LP_READ_REVERSE_ERROR_COUNTERS                    = 0x04,
        LP_VERIFY_ERROR_COUNTERS                          = 0x05,
        LP_NON_MEDIUM_ERROR                               = 0x06,
        LP_LAST_N_ERROR_EVENTS                            = 0x07,
        LP_FORMAT_STATUS_LOG_PAGE                         = 0x08,
        LP_LAST_N_DEFFERRED_ERRORS_OR_ASYNCHRONOUS_EVENTS = 0x0B,
        LP_LOGICAL_BLOCK_PROVISIONING                     = 0x0C,
        LP_TEMPERATURE                                    = 0x0D,
        LP_ENVIRONMENTAL_LIMITS                           = 0x0D,
        LP_ENVIRONMENTAL_REPORTING                        = 0x0D,
        LP_START_STOP_CYCLE_COUNTER                       = 0x0E,
        LP_UTILIZATION                                    = 0x0E,
        LP_APPLICATION_CLIENT                             = 0x0F,
        LP_SELF_TEST_RESULTS                              = 0x10,
        LP_SOLID_STATE_MEDIA                              = 0x11,
        LP_ZONED_DEVICE_STATISTICS                        = 0x14, // subpage 01
        LP_BACKGROUND_SCAN_RESULTS                        = 0x15,
        LP_PENDING_DEFECTS                                = 0x15,
        LP_LPS_MISALLIGNMENT                              = 0x15,
        LP_ATA_PASSTHROUGH_RESULTS                        = 0x16,
        LP_NON_VOLITILE_CACHE                             = 0x17,
        LP_PROTOCOL_SPECIFIC_PORT                         = 0x18,
        LP_CACHE_MEMORY_STATISTICS                        = 0x19,
        LP_GENERAL_STATISTICS_AND_PERFORMANCE             = 0x19,
        LP_GROUP_STATISTICS_AND_PERFORMANCE               = 0x19,
        LP_POWER_CONDITIONS_TRANSITIONS                   = 0x1A,
        LP_INFORMATION_EXCEPTIONS                         = 0x2F,
    } eScsiLogPages;

    typedef enum eScsiLogPageLengthsEnum // only lengths that are specified are in here. Some pages may not have a set
                                         // length
    {
        LP_SELF_TEST_RESULTS_LEN = 404,
        LP_TEMPERATURE_LEN       = 16, // this is only set to this size because there are currently only 2 temperature
                                       // parameters defined in the spec and this size takes that into account
        LP_SOLID_STATE_MEDIA_LEN =
            12, // this is only set to this size since only 1 parameter code is currently defined in the SBC spec
        LP_INFORMATION_EXCEPTIONS_LEN = 12, // setting to 12 since a SAT device will only likely return 12 bytes of
                                            // data....this shouldn't be used when reading this page from a SAS device.
    } eScsiLogPageLengths;

    typedef enum eScsiLogPageFmtAndLink
    {
        LP_FMT_AND_LINK_BOUNDED_DATA_COUNTER              = 0x00,
        LP_FMT_AND_LINK_ASCII_FORMAT_LIST                 = 0x01,
        LP_FMT_AND_LINK_BOUNDED_OR_UNBOUNDED_DATA_COUNTER = 0x02,
        LP_FMT_AND_LINK_BINARY_FORMAT_LIST                = 0x03
    } eScsiLogPageFmtAndLink;

//! \def SCSI_FORMAT_STATUS_LOG_PAGE_MAX_LENGTH
//! \brief Conservative maximum buffer size for the FORMAT STATUS log page (0x08).
//!        Derivation: LOG_PAGE_HEADER_LENGTH (4)
//!          + SCSI_LOG_PARAMETER_HEADER_LENGTH + SCSI_LOG_PARAMETER_MAX_DATA_LENGTH (4+255) for param 0x0000
//!          + SCSI_LOG_PARAMETER_HEADER_LENGTH + 8 (4+8) for params 0x0001, 0x0002, 0x0003
//!          + SCSI_LOG_PARAMETER_HEADER_LENGTH + 4 (4+4) for param 0x0004
//!          = 4 + 259 + 12 + 12 + 12 + 8 = 307 bytes.
//!        The SBC-4 spec maximum is 60 bytes (param 0 is at most 8 bytes of data);
//!        this value uses UINT8_MAX as the param 0 data length as a defensive upper bound.
#define SCSI_FORMAT_STATUS_LOG_PAGE_MAX_LENGTH UINT16_C(307)

#define MODE_PARAMETER_HEADER_6_LEN            UINT8_C(4)
#define MODE_PARAMETER_HEADER_10_LEN           UINT8_C(8)

#define MODE_HEADER_6_MP_LEN_OFFSET            (0)
#define MODE_HEADER_6_MEDIUM_TYPE_OFFSET       (1)
#define MODE_HEADER_6_DEV_SPECIFIC             (2)
#define MODE_HEADER_6_BLK_DESC_OFFSET          (3)

#define MODE_HEADER_10_MP_LEN_OFFSET           (0)
#define MODE_HEADER_10_MEDIUM_TYPE_OFFSET      (2)
#define MODE_HEADER_10_DEV_SPECIFIC            (3)
#define MODE_HEADER_10_BLK_DESC_OFFSET         (6)

#define GENERAL_BLOCK_DESCRIPTOR_LEN                                                                                   \
    UINT8_C(8) // for all devices without longLBA set and NOT direct access block devices
#define GEN_BLK_DESC_DENSITY_CODE_OFFSET         (0)
#define GEN_BLK_DESC_NUM_BLOCKS_MSB_OFFSET       (1)
#define GEN_BLK_DESC_NUM_BLOCKS_LSB_OFFSET       (3)
#define GEN_BLK_DESC_BLOCK_LEN_MSB_OFFSET        (5)
#define GEN_BLK_DESC_BLOCK_LEN_LSB_OFFSET        (7)

#define SHORT_LBA_BLOCK_DESCRIPTOR_LEN           UINT8_C(8) // for mode sense/select 6
#define SHORT_LBA_BLK_DESC_NUM_BLOCKS_MSB_OFFSET (0)
#define SHORT_LBA_BLK_DESC_NUM_BLOCKS_LSB_OFFSET (3)
#define SHORT_LBA_BLK_DESC_BLOCK_LEN_MSB_OFFSET  (5)
#define SHORT_LBA_BLK_DESC_BLOCK_LEN_LSB_OFFSET  (7)

#define LONG_LBA_BLOCK_DESCRIPTOR_LEN            UINT8_C(16) // for mode sense/select 10
#define LONG_LBA_BLK_DESC_NUM_BLOCKS_MSB_OFFSET  (0)
#define LONG_LBA_BLK_DESC_NUM_BLOCKS_LSB_OFFSET  (7)
#define LONG_LBA_BLK_DESC_BLOCK_LEN_MSB_OFFSET   (12)
#define LONG_LBA_BLK_DESC_BLOCK_LEN_LSB_OFFSET   (15)

#define LOG_PAGE_HEADER_LENGTH                   UINT8_C(4)

#define READ_CAPACITY_10_LEN                     UINT8_C(8)
#define READ_CAPACITY_16_LEN                     UINT8_C(32)

    typedef enum eDirectAccessMediumTypeEnum
    {
        MEDIUM_TYPE_DEFAULT                            = 0x00,
        MEDIUM_TYPE_FLEX_DISK_SINGLE_SIDED_UNSPECIFIED = 0x01,
        MEDIUM_TYPE_FLEX_DISK_DOUBLE_SIDED_UNSPECIFIED = 0x02,
        // 4 & 5 missing
        // Flexible disks
        MEDIUM_TYPE_8IN_6B_631RAD_48TD_SS = 0x05,
        MEDIUM_TYPE_ANSI_X3_73            = 0x05,
        MEDIUM_TYPE_8IN_6B_631RAD_48TD_DS = 0x06,
        // 7, 8 missing
        MEDIUM_TYPE_8IN_13B_262RAD_48TD_SS = 0x09,
        MEDIUM_TYPE_ANSI_X3_121            = 0x0A,
        // B, C missing
        MEDIUM_TYPE_ANSI_X3_82 = 0x0D,
        // E, F, 10, 11 missing
        MEDIUM_TYPE_ANSI_X3_125 = 0x12,
        // 13, 14, 15 missing
        MEDIUM_TYPE_ANSI_X3_126 = 0x16,
        // 17, 18, 19 missing
        MEDIUM_TYPE_ISO_IS_8630 = 0x1A,
        // 1B, 1C, 1D missing
        MEDIUM_TYPE_ANSI_X3_137 = 0x1E,
        // Direct Access Magnetic Tape
        MEDIUM_TYPE_12TRK_394FTPMM = 0x40,
        MEDIUM_TYPE_24TRK_394FRPMM = 0x44,
        // 80h - FFh are vendor specific
        MEDIUM_TYPE_VENDOR_BEGIN = 0x80,
        MEDIUM_TYPE_VENDOR_END   = 0xFF
    } eDirectAccessMediumType;

    typedef enum eModeDensityCodeEnum
    {
        DENSITY_CODE_DEFAULT                      = 0x00,
        DENSITY_CODE_FLEXIBLE_DISK_SINGLE_DENSITY = 0x01,
        DENSITY_CODE_FLEXIBLE_DISK_DOUBLE_DENSITY = 0x02,
        // 80h - FFh are vendor specific
        DENSITY_CODE_VENDOR_BEGIN = 0x80,
        DENSITY_CODE_VENDOR_END   = 0xFF
    } eModeDensityCode;

    typedef enum eSCSIPeripheralQualifierEnum
    {
        PERIPHERAL_QUALIFIER_ACCESSIBLE_TO_TASK_ROUTER                 = 0x00,
        PERIPHERAL_QUALIFIER_NOT_ACCESSIBLE_TO_TASK_ROUTER_BUT_CAPABLE = 0x01,
        PERIPHERAL_QUALIFIER_RESERVED_2                                = 0x02,
        PERIPHERAL_QUALIFIER_NOT_ACCESSIBLE_TO_TASK_ROUTER             = 0x03,
        PERIPHERAL_QUALIFIER_RESERVED_4                                = 0x04,
        PERIPHERAL_QUALIFIER_RESERVED_5                                = 0x05,
        PERIPHERAL_QUALIFIER_RESERVED_6                                = 0x06,
        PERIPHERAL_QUALIFIER_RESERVED_7                                = 0x07
    } eSCSIPeripheralQualifier;

    typedef enum eSCSIPeripheralDeviceTypeEnum
    {
        PERIPHERAL_DIRECT_ACCESS_BLOCK_DEVICE        = 0x00,
        PERIPHERAL_SEQUENTIAL_ACCESS_BLOCK_DEVICE    = 0x01,
        PERIPHERAL_PRINTER_DEVICE                    = 0x02,
        PERIPHERAL_PROCESSOR_DEVICE                  = 0x03,
        PERIPHERAL_WRITE_ONCE_DEVICE                 = 0x04,
        PERIPHERAL_CD_DVD_DEVICE                     = 0x05,
        PERIPHERAL_SCANNER_DEVICE                    = 0x06,
        PERIPHERAL_OPTICAL_MEMORY_DEVICE             = 0x07,
        PERIPHERAL_MEDIUM_CHANGER_DEVICE             = 0x08,
        PERIPHERAL_COMMUNICATIONS_DEVICE             = 0x09,
        PERIPHERAL_ASC_IT8_1                         = 0x0A, // ASC IT8 (Graphic arts pre-press devices)
        PERIPHERAL_ASC_IT8_2                         = 0x0B, // ASC IT8 (Graphic arts pre-press devices)
        PERIPHERAL_STORAGE_ARRAY_CONTROLLER_DEVICE   = 0x0C,
        PERIPHERAL_ENCLOSURE_SERVICES_DEVICE         = 0x0D,
        PERIPHERAL_SIMPLIFIED_DIRECT_ACCESS_DEVICE   = 0x0E,
        PERIPHERAL_OPTICAL_CARD_READER_WRITER_DEVICE = 0x0F,
        PERIPHERAL_BRIDGE_CONTROLLER_COMMANDS        = 0x10,
        PERIPHERAL_OBJECT_BASED_STORAGE_DEVICE       = 0x11,
        PERIPHERAL_AUTOMATION_DRIVE_INTERFACE        = 0x12,
        PERIPHERAL_SECURITY_MANAGER_DEVICE           = 0x13,
        PERIPHERAL_HOST_MANAGED_ZONED_BLOCK_DEVICE   = 0x14,
        PERIPHERAL_RESERVED3                         = 0x15,
        PERIPHERAL_RESERVED4                         = 0x16,
        PERIPHERAL_RESERVED5                         = 0x17,
        PERIPHERAL_RESERVED6                         = 0x18,
        PERIPHERAL_RESERVED7                         = 0x19,
        PERIPHERAL_RESERVED8                         = 0x1A,
        PERIPHERAL_RESERVED9                         = 0x1B,
        PERIPHERAL_RESERVED10                        = 0x1C,
        PERIPHERAL_RESERVED11                        = 0x1D,
        PERIPHERAL_WELL_KNOWN_LOGICAL_UNIT           = 0x1E,
        PERIPHERAL_UNKNOWN_OR_NO_DEVICE_TYPE         = 0x1F
    } eSCSIPeripheralDeviceType;

    typedef enum eSCSIAddressDescriptorsEnum
    {
        AD_SHORT_BLOCK_FORMAT_ADDRESS_DESCRIPTOR               = 0x00,
        AD_EXTENDED_BYTES_FROM_INDEX_FORMAT_ADDRESS_DESCRIPTOR = 0x01,
        AD_EXTENDED_PHYSICAL_SECTOR_FORMAT_ADDRESS_DESCRIPTOR  = 0x02,
        AD_LONG_BLOCK_FORMAT_ADDRESS_DESCRIPTOR                = 0x03,
        AD_BYTES_FROM_INDEX_FORMAT_ADDRESS_DESCRIPTOR          = 0x04,
        AD_PHYSICAL_SECTOR_FORMAT_ADDRESS_DESCRIPTOR           = 0x05,
        AD_VENDOR_SPECIFIC                                     = 0x06,
        AD_RESERVED                                            = 0x07
    } eSCSIAddressDescriptors;

    typedef enum eSCSIAddressDescriptorTypeLenEnum
    {
        AD_LEN_SHORT_BLOCK_FORMAT_ADDRESS_DESCRIPTOR               = 4,
        AD_LEN_EXTENDED_BYTES_FROM_INDEX_FORMAT_ADDRESS_DESCRIPTOR = 8,
        AD_LEN_EXTENDED_PHYSICAL_SECTOR_FORMAT_ADDRESS_DESCRIPTOR  = 8,
        AD_LEN_LONG_BLOCK_FORMAT_ADDRESS_DESCRIPTOR                = 8,
        AD_LEN_BYTES_FROM_INDEX_FORMAT_ADDRESS_DESCRIPTOR          = 8,
        AD_LEN_PHYSICAL_SECTOR_FORMAT_ADDRESS_DESCRIPTOR           = 8,
        AD_LEN_VENDOR_SPECIFIC = 1, // Unknown, but using 1 since this may be used during division
        AD_LEN_RESERVED        = 1  // Unknown, but using 1 since this may be used during division
    } eSCSIAddressDescriptorTypeLen;

#define SCSI_DEFECT_DATA_10_HEADER_LEN UINT32_C(4)
#define SCSI_DEFECT_DATA_12_HEADER_LEN UINT32_C(8)

    // for the report supported operations command
    typedef enum eSCSIReportingOptionsEnum
    {
        REPORT_ALL                                                  = 0x0,
        REPORT_OPERATION_CODE                                       = 0x1,
        REPORT_OPERATION_CODE_AND_SERVICE_ACTION                    = 0x2,
        REPORT_OPERATION_CODE_AND_SERVICE_ACTION_ONE_COMMAND_FORMAT = 0x3,
    } eSCSIReportingOptions;

    // for SCSI send/receive diagnostics commands
    typedef enum eSCSIDiagnosticPagesEnum
    {
        DIAG_PAGE_SUPPORTED_PAGES = 0x00,
        // SES - 01h - 2Fh
        DIAG_PAGE_CONFIGURATION                        = 0x01,
        DIAG_PAGE_ENCLOSURE_CONTROL_STATUS             = 0x02,
        DIAG_PAGE_HELP_TEXT                            = 0x03,
        DIAG_PAGE_STRING                               = 0x04,
        DIAG_PAGE_THRESHOLD                            = 0x05,
        DIAG_PAGE_ARRAY_CONTROL                        = 0x06, // obsolete since SES2
        DIAG_PAGE_ELEMENT_DESCRIPTOR                   = 0x07,
        DIAG_PAGE_SHORT_ENCLOSURE_STATUS               = 0x08,
        DIAG_PAGE_ENCLOSURE_BUSY                       = 0x09,
        DIAG_PAGE_ADDITIONAL_ELEMENT_STATUS            = 0x0A,
        DIAG_PAGE_SUBENCLOSURE_HELP_TEXT               = 0x0B,
        DIAG_PAGE_SUBENCLOSURE_STRING                  = 0x0C,
        DIAG_PAGE_SUPPORTED_SES_DIAGNOSTIC_PAGES       = 0x0D,
        DIAG_PAGE_DOWNLOAD_MICROCODE_CONTROL_STATUS    = 0x0E,
        DIAG_PAGE_SUBENCLOSURE_NICKNAME_CONTROL_STATUS = 0x0F,
        // SPC 30h - 3F
        DIAG_PAGE_PROTOCOL_SPECIFIC = 0x3F,
        // SBC 40h - 7Fh
        DIAG_PAGE_TRANSLATE_ADDRESS = 0x40,
        DIAG_PAGE_DEVICE_STATUS     = 0x41, // obsolete since SBC2
        DIAG_PAGE_REBUILD_ASSIST    = 0x42,
    } eSCSIDiagnosticPages;

    typedef enum eSCSISelfTestCodesEnum
    {
        SCSI_STC_UNUSED                        = 0x00, // unused/no self test requested in send diagnostic command
        SCSI_STC_BACKGROUND_SHORT_SELF_TEST    = 0x01,
        SCSI_STC_BACKGROUND_EXTENDED_SELF_TEST = 0x02,
        SCSI_STC_BACKGROUND_RESERVED_3         = 0x03,
        SCSI_STC_ABORT_SELF_TEST               = 0x04, // abort self test
        SCSI_STC_FOREGROUND_SHORT_SELF_TEST    = 0x05,
        SCSI_STC_FOREGROUND_EXTENDED_SELF_TEST = 0x06,
        SCSI_STC_FOREGROUND_RESERVED_7         = 0x07 // reserved for future use
    } eSCSISelfTestCodes;

#define SCSI_LOG_PARAMETER_HEADER_LENGTH UINT8_C(4) // bytes
#define SCSI_VPD_PAGE_HEADER_LENGTH      UINT8_C(4) // bytes
#define SCSI_DIAG_PAGE_HEADER_LENGTH     UINT8_C(4) // bytes - RECEIVE DIAGNOSTIC RESULTS page header

//! \def SCSI_LOG_PARAMETER_MAX_DATA_LENGTH
//! \brief Maximum data length of a single log page parameter entry.
//!        The PARAMETER LENGTH field in a log page parameter descriptor is 1 byte
//!        (uint8_t), so the maximum data payload per parameter is UINT8_MAX = 255 bytes.
#define SCSI_LOG_PARAMETER_MAX_DATA_LENGTH UINT8_MAX

//! \def SCSI_LOG_SUPPORTED_PAGES_MAX_LENGTH
//! \brief Maximum byte length of the LP_SUPPORTED_LOG_PAGES list (no subpages).
//!        The log page code field is 6 bits, so at most 64 unique page codes,
//!        each reported as 1 byte, plus the 4-byte page header = 68 bytes.
//!        This is a hard spec-derived ceiling; no conformant device can return more.
#define SCSI_LOG_SUPPORTED_PAGES_MAX_LENGTH UINT16_C(68)

//! \def SCSI_LOG_SUPPORTED_SUBPAGES_MAX_LENGTH
//! \brief Practical maximum byte length of the LP_SUPPORTED_LOG_PAGES_AND_SUBPAGES
//!        list for a direct-access block device (SPC-5 + SBC-4 + SAT + ZBC +
//!        Seagate vendor pages). Each entry is a 2-byte (page, subpage) pair.
//!        Derivation (88 entries x 2 bytes) + 4-byte header = 180 bytes:
//!          - SPC/SBC standard pages with single subpage 0x00: 15 pages
//!          - Page 0x00 (supported pages): subpages 0x00 and 0xFF = 2 entries
//!          - Page 0x0D (temperature/environmental): subpages 0x00, 0x01, 0x02 = 3
//!          - Page 0x0E (start-stop/utilization): subpages 0x00, 0x01 = 2
//!          - Page 0x14 (zoned device statistics): subpage 0x01 = 1
//!          - Page 0x15 (background scan/pending defects/LPS): 0x00, 0x01, 0x02 = 3
//!          - Page 0x18 (protocol specific port): subpage 0x00 = 1
//!          - Page 0x19 (general/group/cache stats): 0x00, 0x01-0x1F, 0x20 = 33
//!          - Page 0x37 (Seagate cache statistics): subpage 0x00 = 1
//!          - Page 0x3D (Seagate FARM): subpages 0x03, 0x04, 0x10-0x1F,
//!                                      0xC0, 0xC1, 0xC2-0xC7 = 26
//!          - Page 0x3E (Seagate factory log): subpage 0x00 = 1
#define SCSI_LOG_SUPPORTED_SUBPAGES_MAX_LENGTH UINT16_C(180)

//! \def SCSI_LOG_SUPPORTED_SUBPAGES_THEORETICAL_MAX_LENGTH
//! \brief Absolute theoretical ceiling for the LP_SUPPORTED_LOG_PAGES_AND_SUBPAGES
//!        list: 64 possible page codes x 256 possible subpages x 2 bytes per entry
//!        + 4-byte header = 32,772 bytes. No real device approaches this; use
//!        SCSI_LOG_SUPPORTED_SUBPAGES_MAX_LENGTH for practical allocation and use
//!        this value only as a sanity-check upper bound in loop guards.
#define SCSI_LOG_SUPPORTED_SUBPAGES_THEORETICAL_MAX_LENGTH UINT16_C(32772)

    // The values in here may be incomplete. They are from the SPC5 spec, Table E.19 - Standard Code value guidelines
    typedef enum eStandardCodeEnum
    {
        STANDARD_CODE_NOT_SUPPORTED = 0,
        // 1 - 8 architecture model
        STANDARD_CODE_SAM  = 1,
        STANDARD_CODE_SAM2 = 2,
        STANDARD_CODE_SAM3 = 3,
        STANDARD_CODE_SAM4 = 4,
        STANDARD_CODE_SAM5 = 5,
        STANDARD_CODE_SAM6 = 6,
        // 9-64 Command Set
        STANDARD_CODE_SPC  = 9,
        STANDARD_CODE_MMC  = 10,
        STANDARD_CODE_SCC  = 11,
        STANDARD_CODE_SBC  = 12,
        STANDARD_CODE_SMC  = 13,
        STANDARD_CODE_SES  = 14,
        STANDARD_CODE_SCC2 = 15,
        STANDARD_CODE_SSC  = 16,
        STANDARD_CODE_RBC  = 17,
        STANDARD_CODE_MMC2 = 18,
        STANDARD_CODE_SPC2 = 19,
        STANDARD_CODE_OCRW = 20,
        STANDARD_CODE_MMC3 = 21,
        STANDARD_CODE_RMC  = 22,
        STANDARD_CODE_SMC2 = 23,
        STANDARD_CODE_SPC3 = 24,
        STANDARD_CODE_SBC2 = 25,
        STANDARD_CODE_OSD  = 26,
        STANDARD_CODE_SSC2 = 27,
        STANDARD_CODE_BCC  = 28,
        STANDARD_CODE_MMC4 = 29,
        STANDARD_CODE_ADC  = 30,
        STANDARD_CODE_SES2 = 31,
        STANDARD_CODE_SSC3 = 32,
        STANDARD_CODE_MMC5 = 33,
        STANDARD_CODE_OSD2 = 34,
        STANDARD_CODE_SPC4 = 35,
        STANDARD_CODE_SMC3 = 36,
        STANDARD_CODE_ADC2 = 37,
        STANDARD_CODE_SBC3 = 38,
        STANDARD_CODE_MMC6 = 39,
        STANDARD_CODE_ADC3 = 40,
        STANDARD_CODE_SSC4 = 41,
        STANDARD_CODE_OSD3 = 43,
        STANDARD_CODE_SES3 = 44,
        STANDARD_CODE_SSC5 = 45,
        STANDARD_CODE_SPC5 = 46,
        STANDARD_CODE_SFSC = 47,
        STANDARD_CODE_SBC4 = 48,
        STANDARD_CODE_ZBC  = 49,
        STANDARD_CODE_ADC4 = 50,
        STANDARD_CODE_ZBC2 = 51,
        STANDARD_CODE_SES4 = 52,
        // 65 - 84 Physical Mapping protocol
        STANDARD_CODE_SSA_TL2 = 65,
        STANDARD_CODE_SSA_TL1 = 66,
        STANDARD_CODE_SSA_S3P = 67,
        STANDARD_CODE_SSA_S2P = 68,
        STANDARD_CODE_SIP     = 69,
        STANDARD_CODE_FCP     = 70,
        STANDARD_CODE_SBP2    = 71,
        STANDARD_CODE_FCP2    = 72,
        STANDARD_CODE_SST     = 73,
        STANDARD_CODE_SRP     = 74,
        STANDARD_CODE_iSCSI   = 75,
        STANDARD_CODE_SBP3    = 76,
        STANDARD_CODE_SRP2    = 77,
        STANDARD_CODE_ADP     = 78,
        STANDARD_CODE_ADT     = 79,
        STANDARD_CODE_FCP3    = 80,
        STANDARD_CODE_ADT2    = 81,
        STANDARD_CODE_FCP4    = 82,
        STANDARD_CODE_ADT3    = 83,
        // 85 - 94 Parallel SCSI Physical
        STANDARD_CODE_SPI    = 85,
        STANDARD_CODE_FAST20 = 86,
        STANDARD_CODE_SPI2   = 87,
        STANDARD_CODE_SPI3   = 88,
        STANDARD_CODE_EPI    = 89,
        STANDARD_CODE_SPI4   = 90,
        STANDARD_CODE_SPI5   = 91,
        // 95 - 104 Serial Attached SCSI
        STANDARD_CODE_SAS    = 95,
        STANDARD_CODE_SAS1_1 = 96,
        STANDARD_CODE_SAS2   = 97,
        STANDARD_CODE_SAS2_1 = 98,
        STANDARD_CODE_SAS3   = 99,
        STANDARD_CODE_SAS4   = 100,
        // 105 - 154 Fibre Channel
        STANDARD_CODE_FC_PH    = 105,
        STANDARD_CODE_FC_AL    = 106,
        STANDARD_CODE_FC_AL2   = 107,
        STANDARD_CODE_AC_PH3   = 108,
        STANDARD_CODE_FC_FS    = 109,
        STANDARD_CODE_FC_PI    = 110,
        STANDARD_CODE_FC_PI2   = 111,
        STANDARD_CODE_FC_FS2   = 112,
        STANDARD_CODE_FC_LS    = 113,
        STANDARD_CODE_FC_SP    = 114,
        STANDARD_CODE_FC_PI3   = 115,
        STANDARD_CODE_FC_PI4   = 116,
        STANDARD_CODE_FC_10GFC = 117,
        STANDARD_CODE_FC_SP2   = 118,
        STANDARD_CODE_FC_FS3   = 119,
        STANDARD_CODE_FC_LS2   = 120,
        STANDARD_CODE_FC_PI5   = 121,
        STANDARD_CODE_FC_PI6   = 122,
        STANDARD_CODE_FC_FS4   = 123,
        STANDARD_CODE_FC_LS3   = 124,
        STANDARD_CODE_FC_SCM   = 149,
        STANDARD_CODE_FC_DA2   = 150,
        STANDARD_CODE_FC_DA    = 151,
        STANDARD_CODE_FC_TAPE  = 152,
        STANDARD_CODE_FC_FLA   = 153,
        STANDARD_CODE_FC_PLDA  = 154,
        // 155 - 164 SSA
        STANDARD_CODE_SSA_PH2 = 155,
        STANDARD_CODE_SSA_PH3 = 156,
        // 165 - 174 IEEE 1394
        STANDARD_CODE_IEEE_1394_1995 = 165,
        STANDARD_CODE_IEEE_1394a     = 166,
        STANDARD_CODE_IEEE_1394b     = 167,
        // 175 - 200 ATAPI & USB
        STANDARD_CODE_ATA_ATAPI6 = 175,
        STANDARD_CODE_ATA_ATAPI7 = 176,
        STANDARD_CODE_ATA_ATAPI8 = 177,
        STANDARD_CODE_USB        = 185,
        STANDARD_CODE_UAS        = 186,
        STANDARD_CODE_ACSx       = 187,
        STANDARD_CODE_UAS2       = 188,
        // 201 - 224 Networking
        // 225 - 244 ATM
        // 245 - 260 Translators
        STANDARD_CODE_SAT  = 245,
        STANDARD_CODE_SAT2 = 246,
        STANDARD_CODE_SAT3 = 247,
        STANDARD_CODE_SAT4 = 248,
        // 261 - 270 SAS Transport Protocols
        STANDARD_CODE_SPL  = 261,
        STANDARD_CODE_SPL2 = 262,
        STANDARD_CODE_SPL3 = 263,
        STANDARD_CODE_SPL4 = 264,
        STANDARD_CODE_SPL5 = 265,
        // 271 - 290 SCSI over PCI Extress Transport Protocols
        STANDARD_CODE_SOP  = 271,
        STANDARD_CODE_PQI  = 272,
        STANDARD_CODE_SOP2 = 273,
        STANDARD_CODE_PQI2 = 274,
        // 291 - 2045 Reserved for Expansion
        STANDARD_CODE_IEEE_1667 = 2046,
        STANDARD_CODE_RESERVED  = 2047
    } eStandardCode;

    typedef enum eMRIEModesEnum
    {
        SCSI_MRIE_NO_REPORTING                                  = 0,
        SCSI_MRIE_ASYNCHRONOUS_EVENT_REPORTING                  = 1, // obsolete
        SCSI_MRIE_GENERATE_UNIT_ATTENTION                       = 2,
        SCSI_MRIE_CONDITIONALLY_GENERATE_RECOVERED_ERROR        = 3,
        SCSI_MRIE_UNCONDITIONALLY_GENERATE_RECOVERED_ERROR      = 4,
        SCSI_MRIE_GENERATE_NO_SENSE                             = 5,
        SCSI_MRIE_ONLY_REPORT_ON_EXCEPTION_CONDITION_ON_REQUEST = 6,
        // modes 7h - Bh are reserved
        // modes Ch - Fh are vendor specific
    } eMRIEModes;

#define SAT_SECURITY_INFO_LEN                                                                                          \
    UINT8_C(16) // security protocol in to receive ATA security information is 16bytes in length from SAT
#define SAT_SECURITY_PASS_LEN                                                                                          \
    UINT8_C(36) // all security protocol out commands that send the password must be 36 bytes in length according to SAT
    // SECURITY_PROTOCOL_ATA_DEVICE_SERVER_PASSWORD = 0xEF (defined in cmds.h for common use)
    typedef enum eSATSecurityDevicePasswordEnum
    {
        SAT_SECURITY_PROTOCOL_SPECIFIC_READ_INFO =
            0x0000, // should only be used to read security protocol information (ATA security info)
        SAT_SECURITY_PROTOCOL_SPECIFIC_SET_PASSWORD     = 0x0001, // setting password and sending data to device
        SAT_SECURITY_PROTOCOL_SPECIFIC_UNLOCK           = 0x0002, // unlocking the drive with a provided password
        SAT_SECURITY_PROTOCOL_SPECIFIC_ERASE_PREPARE    = 0x0003, // erase prepare command. Non-data
        SAT_SECURITY_PROTOCOL_SPECIFIC_ERASE_UNIT       = 0x0004, // erase unit command with provided password
        SAT_SECURITY_PROTOCOL_SPECIFIC_FREEZE_LOCK      = 0x0005, // freeze lock command. Non-data
        SAT_SECURITY_PROTOCOL_SPECIFIC_DISABLE_PASSWORD = 0x0006, // disable password command with provided password
        // All others are reserved
    } eSATSecurityDevicePassword;

    typedef enum eSCSIProtocolIDEnum
    {
        SCSI_PROTOCOL_ID_FIBRE_CHANNEL        = 0x0,
        SCSI_PROTOCOL_ID_SPI                  = 0x1, // Parallel SCSI
        SCSI_PROTOCOL_ID_SSA                  = 0x2, // Serial Storage Architecture
        SCSI_PROTOCOL_ID_SBP                  = 0x3, // IEEE 1394
        SCSI_PROTOCOL_ID_SRP                  = 0x4, // SCSI RDMA
        SCSI_PROTOCOL_ID_iSCSI                = 0x5, // internet SCSI
        SCSI_PROTOCOL_ID_SAS                  = 0x6, // Serial Attached SCSI
        SCSI_PROTOCOL_ID_ADT                  = 0x7, // Automation/Drive interface transport protocol
        SCSI_PROTOCOL_ID_ATA                  = 0x8, // AT Attachment Interface
        SCSI_PROTOCOL_ID_UAS                  = 0x9, // USB Attached SCSI
        SCSI_PROTOCOL_ID_SOP                  = 0xA, // SCSI over PCI express
        SCSI_PROTOCOL_ID_PCIe                 = 0xB, // PCI Express Protocols
        SCSI_PROTOCOL_ID_RESERVED1            = 0xC,
        SCSI_PROTOCOL_ID_RESERVED2            = 0xD,
        SCSI_PROTOCOL_ID_RESERVED3            = 0xE,
        SCSI_PROTOCOL_ID_NO_SPECIFIC_PROTOCOL = 0xF
    } eSCSIProtocolID;

#define REPORT_LUNS_MIN_LENGTH                                                                                         \
    UINT16_C(16) // this is the minimum length from SPC, but this requirement was removed later -TJE

    OPENSEA_TRANSPORT_API bool is_LaCie_USB_Vendor_ID(const char* M_NONNULL t10VendorIdent);
    OPENSEA_TRANSPORT_API bool is_Seagate_USB_Vendor_ID(const char* M_NONNULL t10VendorIdent);
    OPENSEA_TRANSPORT_API bool is_Seagate_SAS_Vendor_ID(const char* M_NONNULL t10VendorIdent);
    OPENSEA_TRANSPORT_API void seagate_Serial_Number_Cleanup(const char* M_NONNULL      t10VendorIdent,
                                                             char* M_NONNULL* M_NONNULL unitSerialNumber,
                                                             size_t                     unitSNSize);

    // SCSI Architecture model status's
    typedef enum eSAMStatusEnum
    {
        SAM_STATUS_GOOD                       = 0x00,
        SAM_STATUS_CHECK_CONDITION            = 0x02,
        SAM_STATUS_CONDITION_MET              = 0x03,
        SAM_STATUS_BUSY                       = 0x04,
        SAM_STATUS_INTERMEDIATE               = 0x10,
        SAM_STATUS_INTERMEDIATE_CONDITION_MET = 0x14,
        SAM_STATUS_RESERVATION_CONFLICT       = 0x18,
        SAM_STATUS_COMMAND_TERMINATED         = 0x22,
        SAM_STATUS_TASK_SET_FULL              = 0x28,
        SAM_STATUS_ACA_ACTIVE                 = 0x30,
        SAM_STATUS_TASK_ABORTED               = 0x40,
    } eSAMStatus;

    typedef enum
    {
        REASSIGN_BLOCKS_LIST_HEADER_LENGTH = 4,
        REASSIGN_BLOCKS_SHORT_LBA_LENGTH   = 4,
        REASSIGN_BLOCKS_LONG_LBA_LENGTH    = 8,
    } eReassignBlocksSizes;

#if defined(__cplusplus)
} // extern "C"
#endif
