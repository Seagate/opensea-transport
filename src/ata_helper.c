//
// Do NOT modify or remove this copyright and license
//
// Copyright (c) 2012-2026 Seagate Technology LLC and/or its Affiliates, All Rights Reserved
//
// This software is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// ******************************************************************************************
//

#include "bit_manip.h"
#include "code_attributes.h"
#include "common_types.h"
#include "error_translation.h"
#include "io_utils.h"
#include "math_utils.h"
#include "memory_safety.h"
#include "precision_timer.h"
#include "string_utils.h"
#include "type_conversion.h"
#include "warning_ctl.h"

#include "ata_helper.h"
#include "ata_helper_func.h"
#include "common_public.h"
#include "scsi_helper_func.h"
#include <ctype.h> //for isprint

typedef enum eATADeviceTypeEnum
{
    ATA_DEVICE_TYPE_NONE,
    ATA_DEVICE_TYPE_ATA,
    ATA_DEVICE_TYPE_ATAPI,
    ATA_DEVICE_TYPE_SATA_RESERVED_1,
    ATA_DEVICE_TYPE_SATA_RESERVED_2,
    ATA_DEVICE_TYPE_CE_ATA,
    ATA_DEVICE_TYPE_HOST_MANGED_ZONED
} eATADeviceType;

static eATADeviceType get_ATA_Device_Type_From_Signature(ataReturnTFRs* rtfrs)
{
    eATADeviceType type = ATA_DEVICE_TYPE_NONE;
    if (rtfrs != M_NULLPTR)
    {
        if (rtfrs->secCnt == 0x01 && rtfrs->lbaLow == 0x01)
        {
            if (rtfrs->lbaMid == 0x00 && rtfrs->lbaHi == 0x00)
            {
                type = ATA_DEVICE_TYPE_ATA;
            }
            else if (rtfrs->lbaMid == 0xCD && rtfrs->lbaHi == 0xAB)
            {
                type = ATA_DEVICE_TYPE_HOST_MANGED_ZONED;
            }
            else if (rtfrs->lbaMid == 0x14 && rtfrs->lbaHi == 0xEB)
            {
                type = ATA_DEVICE_TYPE_ATAPI;
            }
            else if (rtfrs->lbaMid == 0xCE && rtfrs->lbaHi == 0xAA)
            {
                type = ATA_DEVICE_TYPE_CE_ATA;
            }
            else if (rtfrs->lbaMid == 0x3C && rtfrs->lbaHi == 0xC3)
            {
                type = ATA_DEVICE_TYPE_SATA_RESERVED_1;
            }
            else if (rtfrs->lbaMid == 0x69 && rtfrs->lbaHi == 0x96)
            {
                type = ATA_DEVICE_TYPE_SATA_RESERVED_2;
            }
        }
        else if (rtfrs->lbaMid == 0xCE && rtfrs->lbaHi == 0xAA)
        {
            // CE ATA does not require sector count and lba low set to 1
            type = ATA_DEVICE_TYPE_CE_ATA;
        }
    }
    return type;
}

// This is a basic validity indicator for a given ATA identify word. Checks that it is non-zero and not FFFFh
OPENSEA_TRANSPORT_API bool is_ATA_Identify_Word_Valid(uint16_t word)
{
    bool valid = false;
    if (word != UINT16_C(0) && word != UINT16_MAX)
    {
        valid = true;
    }
    return valid;
}

OPENSEA_TRANSPORT_API bool is_ATA_Identify_Word_Valid_With_Bits_14_And_15(uint16_t word)
{
    bool valid = false;
    if (is_ATA_Identify_Word_Valid(word) && (word & BIT15) == 0 && (word & BIT14) == BIT14)
    {
        valid = true;
    }
    return valid;
}

OPENSEA_TRANSPORT_API bool is_ATA_Identify_Word_Valid_SATA(uint16_t word)
{
    bool valid = false;
    if (is_ATA_Identify_Word_Valid(word) && (word & BIT0) == 0)
    {
        valid = true;
    }
    return valid;
}

static bool is_Buffer_Non_Zero(const uint8_t* ptrData, uint32_t dataLen)
{
    bool isNonZero = false;
    if (ptrData != M_NULLPTR)
    {
        for (uint32_t iter = UINT32_C(0); iter < dataLen; ++iter)
        {
            if (ptrData[iter] != 0)
            {
                isNonZero = true;
                break;
            }
        }
    }
    return isNonZero;
}

M_PARAM_RW(1)
M_PARAM_RW_SIZE(4, 5)
static M_INLINE eReturnValues send_ATA_Read_Log_Ext_Cmd_impl(tDevice* M_NONNULL device,
                                                             uint8_t            logAddress,
                                                             uint16_t           pageNumber,
                                                             uint8_t* M_NONNULL ptrData,
                                                             uint32_t           dataSize,
                                                             uint16_t           featureRegister)
{
    eReturnValues ret = NOT_SUPPORTED;
    if (device->drive_info.ata_Options.generalPurposeLoggingSupported)
    {
        bool dmaRetry           = false;
        bool sataLogRequiresPIO = false;
        if (!device->drive_info.ata_Options.sataReadLogDMASameAsPIO &&
            (logAddress == ATA_LOG_NCQ_COMMAND_ERROR_LOG || logAddress == ATA_LOG_SATA_PHY_EVENT_COUNTERS_LOG))
        {
            // special case for SATA NCQ error log and Phy event counters log!
            //  Old drives may require PIO mode to read these logs!
            // This uses SATA id word 76 to identify the case and adjust which command to issue in this case.
            sataLogRequiresPIO = true;
        }
        if (get_tDevice_ATA_DMA_Mode(device) != ATA_DMA_MODE_NO_DMA &&
            device->drive_info.ata_Options.readLogWriteLogDMASupported && !sataLogRequiresPIO)
        {
            // try a read log ext DMA command
            ret = ata_Read_Log_Ext(device, logAddress, pageNumber, ptrData, dataSize, true, featureRegister);
            if (ret == SUCCESS)
            {
                return ret;
            }
            else
            {
                // Checking for illegal request, invalid field in CDB since this is what we've seen reported when DMA
                // commands are not supported.
                if (is_Invalid_Field_In_CDB(device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN))
                {
                    // turn off DMA mode
                    dmaRetry                                                   = true;
                    device->drive_info.ata_Options.readLogWriteLogDMASupported = false;
                }
                else
                {
                    // we likely had a failure not related to DMA mode command, so return the error
                    return ret;
                }
            }
        }
        // Send PIO Command
        ret = ata_Read_Log_Ext(device, logAddress, pageNumber, ptrData, dataSize, false, featureRegister);
        if (dmaRetry && ret != SUCCESS)
        {
            // this means something else is wrong, and it's not the DMA mode, so we can turn it back on
            device->drive_info.ata_Options.readLogWriteLogDMASupported = true;
        }
    }
    return ret;
}

// This will send a read log ext command, and if it's DMA and sense data tells us that we had an invalid field in CDB,
// then we retry with PIO mode
OPENSEA_TRANSPORT_API eReturnValues send_ATA_Read_Log_Ext_Cmd(const tDevice* M_NONNULL device,
                                                              uint8_t                  logAddress,
                                                              uint16_t                 pageNumber,
                                                              uint8_t* M_NONNULL       ptrData,
                                                              uint32_t                 dataSize,
                                                              uint16_t                 featureRegister)
{
    explicit_zeroes(ptrData, dataSize);
    return send_ATA_Read_Log_Ext_Cmd_impl(M_CONST_CAST(tDevice*, device), logAddress, pageNumber, ptrData, dataSize,
                                          featureRegister);
}

M_PARAM_RW(1)
M_PARAM_RO_SIZE(4, 5)
static M_INLINE eReturnValues send_ATA_Write_Log_Ext_Cmd_impl(tDevice* M_NONNULL device,
                                                              uint8_t            logAddress,
                                                              uint16_t           pageNumber,
                                                              uint8_t* M_NONNULL ptrData,
                                                              uint32_t           dataSize,
                                                              bool               forceRTFRs)
{
    eReturnValues ret = NOT_SUPPORTED;
    if (device->drive_info.ata_Options.generalPurposeLoggingSupported)
    {
        bool dmaRetry = false;
        if (get_tDevice_ATA_DMA_Mode(device) != ATA_DMA_MODE_NO_DMA &&
            device->drive_info.ata_Options.readLogWriteLogDMASupported)
        {
            // try a write log ext DMA command
            ret = ata_Write_Log_Ext(device, logAddress, pageNumber, ptrData, dataSize, true, forceRTFRs);
            if (ret == SUCCESS)
            {
                return ret;
            }
            else
            {
                // Checking for illegal request, invalid field in CDB since this is what we've seen reported when DMA
                // commands are not supported.
                if (is_Invalid_Field_In_CDB(device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN))
                {
                    // turn off DMA mode
                    dmaRetry                                                   = true;
                    device->drive_info.ata_Options.readLogWriteLogDMASupported = false;
                }
                else
                {
                    // we likely had a failure not related to DMA mode command, so return the error
                    return ret;
                }
            }
        }
        // Send PIO command
        ret = ata_Write_Log_Ext(device, logAddress, pageNumber, ptrData, dataSize, false, forceRTFRs);
        if (dmaRetry && ret != SUCCESS)
        {
            // this means something else is wrong, and it's not the DMA mode, so we can turn it back on
            device->drive_info.ata_Options.readLogWriteLogDMASupported = true;
        }
    }
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_Write_Log_Ext_Cmd(const tDevice* M_NONNULL device,
                                                               uint8_t                  logAddress,
                                                               uint16_t                 pageNumber,
                                                               uint8_t* M_NONNULL       ptrData,
                                                               uint32_t                 dataSize,
                                                               bool                     forceRTFRs)
{
    return send_ATA_Write_Log_Ext_Cmd_impl(M_CONST_CAST(tDevice*, device), logAddress, pageNumber, ptrData, dataSize,
                                           forceRTFRs);
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_SCT(const tDevice* M_NONNULL device,
                                                 eDataTransferDirection   direction,
                                                 uint8_t                  logAddress,
                                                 uint8_t* M_NONNULL       dataBuf,
                                                 uint32_t                 dataSize,
                                                 bool                     forceRTFRs)
{
    eReturnValues ret = UNKNOWN;
    if (logAddress != ATA_SCT_COMMAND_STATUS && logAddress != ATA_SCT_DATA_TRANSFER)
    {
        return BAD_PARAMETER;
    }
    bool useGPL = device->drive_info.ata_Options.generalPurposeLoggingSupported;
    // This is a hack for some USB drives. While a caller somewhere above this should handle this, this needs to be here
    // to ensure we don't hang these devices.
    if (device->drive_info.passThroughHacks.ataPTHacks.smartCommandTransportWithSMARTLogCommandsOnly)
    {
        useGPL = false;
    }
    if (useGPL)
    {
        if (direction == XFER_DATA_IN)
        {
            ret = send_ATA_Read_Log_Ext_Cmd(device, logAddress, 0, dataBuf, dataSize, 0);
        }
        else if (direction == XFER_DATA_OUT)
        {
            ret = send_ATA_Write_Log_Ext_Cmd(device, logAddress, 0, dataBuf, dataSize, forceRTFRs);
        }
        else
        {
            ret = BAD_PARAMETER;
        }
    }
    else
    {
        if (direction == XFER_DATA_IN) // data in
        {
            ret = ata_SMART_Read_Log(device, logAddress, dataBuf, dataSize);
        }
        else if (direction == XFER_DATA_OUT)
        {
            ret = ata_SMART_Write_Log(device, logAddress, dataBuf, dataSize, forceRTFRs);
        }
        else
        {
            ret = BAD_PARAMETER;
        }
    }
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_SCT_Status(const tDevice* M_NONNULL device,
                                                        uint8_t* M_NONNULL       dataBuf,
                                                        uint32_t                 dataSize)
{
    eReturnValues ret = UNKNOWN;
    if (dataSize < LEGACY_DRIVE_SEC_SIZE)
    {
        return FAILURE;
    }
    explicit_zeroes(dataBuf, dataSize);
    ret = send_ATA_SCT(device, XFER_DATA_IN, ATA_SCT_COMMAND_STATUS, dataBuf, LEGACY_DRIVE_SEC_SIZE, false);

    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_SCT_Command(const tDevice* M_NONNULL device,
                                                         uint8_t* M_NONNULL       dataBuf,
                                                         uint32_t                 dataSize,
                                                         bool                     forceRTFRs)
{
    eReturnValues ret = UNKNOWN;
    if (dataSize < LEGACY_DRIVE_SEC_SIZE)
    {
        return FAILURE;
    }
    ret = send_ATA_SCT(device, XFER_DATA_OUT, ATA_SCT_COMMAND_STATUS, dataBuf, LEGACY_DRIVE_SEC_SIZE, forceRTFRs);

    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_SCT_Data_Transfer(const tDevice* M_NONNULL device,
                                                               eDataTransferDirection   direction,
                                                               uint8_t* M_NONNULL       dataBuf,
                                                               uint32_t                 dataSize)
{
    eReturnValues ret = UNKNOWN;

    ret = send_ATA_SCT(device, direction, ATA_SCT_DATA_TRANSFER, dataBuf, dataSize, false);

    return ret;
}

M_PARAM_RO(1)
M_PARAM_RW_SIZE(4, 5)
M_PARAM_WO(6)
M_PARAM_WO(7)
OPENSEA_TRANSPORT_API eReturnValues send_ATA_SCT_Read_Write_Long(const tDevice* M_NONNULL device,
                                                                 eSCTRWLMode              mode,
                                                                 uint64_t                 lba,
                                                                 uint8_t* M_NONNULL       dataBuf,
                                                                 uint32_t                 dataSize,
                                                                 uint16_t* M_NULLABLE     numberOfECCCRCBytes,
                                                                 uint16_t*                numberOfBlocksRequested)
{
    eReturnValues ret = UNKNOWN;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, readWriteLongCommandSector, LEGACY_DRIVE_SEC_SIZE);

    // action code
    readWriteLongCommandSector[0] = M_Byte0(SCT_READ_WRITE_LONG);
    readWriteLongCommandSector[1] = M_Byte1(SCT_READ_WRITE_LONG);
    // function code set in if below
    // LBA
    readWriteLongCommandSector[4]  = M_Byte0(lba);
    readWriteLongCommandSector[5]  = M_Byte1(lba);
    readWriteLongCommandSector[6]  = M_Byte2(lba);
    readWriteLongCommandSector[7]  = M_Byte3(lba);
    readWriteLongCommandSector[8]  = M_Byte4(lba);
    readWriteLongCommandSector[9]  = M_Byte5(lba);
    readWriteLongCommandSector[10] = RESERVED;
    readWriteLongCommandSector[11] = RESERVED;

    if (mode == SCT_RWL_READ_LONG)
    {
        readWriteLongCommandSector[2] = M_Byte0(SCT_RWL_READ_LONG);
        readWriteLongCommandSector[3] = M_Byte1(SCT_RWL_READ_LONG);

        // send a SCT command
        if (SUCCESS == send_ATA_SCT_Command(device, readWriteLongCommandSector, LEGACY_DRIVE_SEC_SIZE, true))
        {
            if (numberOfECCCRCBytes != M_NULLPTR)
            {
                *numberOfECCCRCBytes = M_BytesTo2ByteValue(device->drive_info.lastCommandRTFRs.lbaLow,
                                                           device->drive_info.lastCommandRTFRs.secCnt);
            }
            if (numberOfBlocksRequested != M_NULLPTR)
            {
                *numberOfBlocksRequested = M_BytesTo2ByteValue(device->drive_info.lastCommandRTFRs.lbaHi,
                                                               device->drive_info.lastCommandRTFRs.lbaMid);
            }
            // Read the SCT data log
            ret = send_ATA_SCT_Data_Transfer(device, XFER_DATA_IN, dataBuf, dataSize);
        }
    }
    else if (mode == SCT_RWL_WRITE_LONG)
    {
        readWriteLongCommandSector[2] = M_Byte0(SCT_RWL_WRITE_LONG);
        readWriteLongCommandSector[3] = M_Byte1(SCT_RWL_WRITE_LONG);

        // send a SCT command
        if (SUCCESS == send_ATA_SCT_Command(device, readWriteLongCommandSector, LEGACY_DRIVE_SEC_SIZE, true))
        {
            if (numberOfECCCRCBytes != M_NULLPTR)
            {
                *numberOfECCCRCBytes = M_BytesTo2ByteValue(device->drive_info.lastCommandRTFRs.lbaLow,
                                                           device->drive_info.lastCommandRTFRs.secCnt);
            }
            if (numberOfBlocksRequested != M_NULLPTR)
            {
                *numberOfBlocksRequested = M_BytesTo2ByteValue(device->drive_info.lastCommandRTFRs.lbaHi,
                                                               device->drive_info.lastCommandRTFRs.lbaMid);
            }
            // Write the SCT data log
            ret = send_ATA_SCT_Data_Transfer(device, XFER_DATA_OUT, dataBuf, dataSize);
        }
    }
    else
    {
        ret = NOT_SUPPORTED;
    }
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_SCT_Write_Same(const tDevice* M_NONNULL device,
                                                            eSCTWriteSameFunctions   functionCode,
                                                            uint64_t                 startLBA,
                                                            uint64_t                 fillCount,
                                                            uint8_t* M_NONNULL       pattern,
                                                            uint64_t                 patternLength)
{
    eReturnValues ret             = UNKNOWN;
    uint8_t*      writeSameBuffer = M_REINTERPRET_CAST(
        uint8_t*, safe_calloc_aligned(LEGACY_DRIVE_SEC_SIZE, sizeof(uint8_t), get_Device_IO_Minimum_Alignment(device)));
    if (!writeSameBuffer)
    {
        perror("Calloc failure!\n");
        return MEMORY_FAILURE;
    }
    // action code
    writeSameBuffer[0] = M_Byte0(SCT_WRITE_SAME);
    writeSameBuffer[1] = M_Byte1(SCT_WRITE_SAME);
    // function code
    writeSameBuffer[2] = M_Byte0(C_CAST(uint16_t, functionCode));
    writeSameBuffer[3] = M_Byte1(C_CAST(uint16_t, functionCode));
    // start
    writeSameBuffer[4]  = M_Byte0(startLBA);
    writeSameBuffer[5]  = M_Byte1(startLBA);
    writeSameBuffer[6]  = M_Byte2(startLBA);
    writeSameBuffer[7]  = M_Byte3(startLBA);
    writeSameBuffer[8]  = M_Byte4(startLBA);
    writeSameBuffer[9]  = M_Byte5(startLBA);
    writeSameBuffer[10] = RESERVED;
    writeSameBuffer[11] = RESERVED;
    // Fill Count
    writeSameBuffer[12] = M_Byte0(fillCount);
    writeSameBuffer[13] = M_Byte1(fillCount);
    writeSameBuffer[14] = M_Byte2(fillCount);
    writeSameBuffer[15] = M_Byte3(fillCount);
    writeSameBuffer[16] = M_Byte4(fillCount);
    writeSameBuffer[17] = M_Byte5(fillCount);
    writeSameBuffer[18] = M_Byte6(fillCount);
    writeSameBuffer[19] = M_Byte7(fillCount);
    // Pattern field (when it applies)
    if (functionCode == WRITE_SAME_BACKGROUND_USE_PATTERN_FIELD ||
        functionCode == WRITE_SAME_FOREGROUND_USE_PATTERN_FIELD)
    {
        uint32_t thePattern  = UINT32_C(0);
        uint64_t patternIter = UINT64_C(0);
        // copy at most a 32bit pattern into thePattern
        for (patternIter = 0; patternIter < patternLength && patternIter < 4; patternIter++)
        {
            thePattern |= pattern[patternIter];
            if ((patternIter + 1) == 4)
            {
                break;
            }
            thePattern = thePattern << 8;
        }
        writeSameBuffer[20] = M_Byte0(thePattern);
        writeSameBuffer[21] = M_Byte1(thePattern);
        writeSameBuffer[22] = M_Byte2(thePattern);
        writeSameBuffer[23] = M_Byte3(thePattern);
    }
    // pattern length (when it applies)
    if (functionCode == WRITE_SAME_BACKGROUND_USE_MULTIPLE_LOGICAL_SECTORS ||
        functionCode == WRITE_SAME_FOREGROUND_USE_MULTIPLE_LOGICAL_SECTORS)
    {
        writeSameBuffer[24] = M_Byte0(patternLength);
        writeSameBuffer[25] = M_Byte1(patternLength);
        writeSameBuffer[26] = M_Byte2(patternLength);
        writeSameBuffer[27] = M_Byte3(patternLength);
        writeSameBuffer[28] = M_Byte4(patternLength);
        writeSameBuffer[29] = M_Byte5(patternLength);
        writeSameBuffer[30] = M_Byte6(patternLength);
        writeSameBuffer[31] = M_Byte7(patternLength);
    }

    ret = send_ATA_SCT_Command(device, writeSameBuffer, LEGACY_DRIVE_SEC_SIZE, false);

    if (functionCode == WRITE_SAME_BACKGROUND_USE_MULTIPLE_LOGICAL_SECTORS ||
        functionCode == WRITE_SAME_FOREGROUND_USE_MULTIPLE_LOGICAL_SECTORS ||
        functionCode == WRITE_SAME_BACKGROUND_USE_SINGLE_LOGICAL_SECTOR ||
        functionCode == WRITE_SAME_FOREGROUND_USE_SINGLE_LOGICAL_SECTOR)
    {
        // send the pattern to the data transfer log
        ret = send_ATA_SCT_Data_Transfer(device, XFER_DATA_OUT, pattern,
                                         C_CAST(uint32_t, patternLength* get_Device_BlockSize(device)));
    }

    safe_free_aligned(&writeSameBuffer);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_SCT_Error_Recovery_Control(const tDevice* M_NONNULL device,
                                                                        uint16_t                 functionCode,
                                                                        uint16_t                 selectionCode,
                                                                        uint16_t* M_NULLABLE     currentValue,
                                                                        uint16_t                 recoveryTimeLimit)
{
    eReturnValues ret                 = UNKNOWN;
    uint8_t*      errorRecoveryBuffer = M_REINTERPRET_CAST(
        uint8_t*, safe_calloc_aligned(LEGACY_DRIVE_SEC_SIZE, sizeof(uint8_t), get_Device_IO_Minimum_Alignment(device)));
    if (!errorRecoveryBuffer)
    {
        perror("Calloc failure!\n");
        return MEMORY_FAILURE;
    }
    // if we are retrieving the current values, then we better have a good pointer...no point in sending the command if
    // we don't
    if ((functionCode == 0x0002 || functionCode == 0x0004) && !currentValue)
    {
        safe_free_aligned(&errorRecoveryBuffer);
        return BAD_PARAMETER;
    }

    // action code
    errorRecoveryBuffer[0] = M_Byte0(SCT_ERROR_RECOVERY_CONTROL);
    errorRecoveryBuffer[1] = M_Byte1(SCT_ERROR_RECOVERY_CONTROL);
    // function code
    errorRecoveryBuffer[2] = M_Byte0(functionCode);
    errorRecoveryBuffer[3] = M_Byte1(functionCode);
    // selection code
    errorRecoveryBuffer[4] = M_Byte0(selectionCode);
    errorRecoveryBuffer[5] = M_Byte1(selectionCode);
    // recovery time limit
    errorRecoveryBuffer[6] = M_Byte0(recoveryTimeLimit);
    errorRecoveryBuffer[7] = M_Byte1(recoveryTimeLimit);

    ret = send_ATA_SCT_Command(device, errorRecoveryBuffer, LEGACY_DRIVE_SEC_SIZE, true);

    if ((functionCode == 0x0002 || functionCode == 0x0004) && currentValue != M_NULLPTR)
    {
        *currentValue =
            M_BytesTo2ByteValue(device->drive_info.lastCommandRTFRs.lbaLow, device->drive_info.lastCommandRTFRs.secCnt);
    }
    safe_free_aligned(&errorRecoveryBuffer);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_SCT_Feature_Control(const tDevice* M_NONNULL device,
                                                                 uint16_t                 functionCode,
                                                                 uint16_t                 featureCode,
                                                                 uint16_t* M_NONNULL      state,
                                                                 uint16_t* M_NONNULL      optionFlags)
{
    eReturnValues ret                  = UNKNOWN;
    uint8_t*      featureControlBuffer = M_REINTERPRET_CAST(
        uint8_t*, safe_calloc_aligned(LEGACY_DRIVE_SEC_SIZE, sizeof(uint8_t), get_Device_IO_Minimum_Alignment(device)));
    if (!featureControlBuffer)
    {
        perror("Calloc Failure!\n");
        return MEMORY_FAILURE;
    }
    // make sure we have valid pointers for state and optionFlags
    if (!state || !optionFlags)
    {
        safe_free_aligned(&featureControlBuffer);
        return BAD_PARAMETER;
    }
    // clear the state and option flags out, unless we are setting something
    if (functionCode != 0x0001)
    {
        *state       = 0;
        *optionFlags = 0;
    }
    // fill in the buffer with the correct information
    // action code
    featureControlBuffer[0] = M_Byte0(SCT_FEATURE_CONTROL);
    featureControlBuffer[1] = M_Byte1(SCT_FEATURE_CONTROL);
    // function code
    featureControlBuffer[2] = M_Byte0(functionCode);
    featureControlBuffer[3] = M_Byte1(functionCode);
    // feature code
    featureControlBuffer[4] = M_Byte0(featureCode);
    featureControlBuffer[5] = M_Byte1(featureCode);
    // state
    featureControlBuffer[6] = M_Byte0(*state);
    featureControlBuffer[7] = M_Byte1(*state);
    // option flags
    featureControlBuffer[8] = M_Byte0(*optionFlags);
    featureControlBuffer[9] = M_Byte1(*optionFlags);

    ret = send_ATA_SCT_Command(device, featureControlBuffer, LEGACY_DRIVE_SEC_SIZE, true);

    // add in copying rtfrs into status or option flags here
    // Guard with ATA_STATUS_BIT_READY: Status=0 means RTFRs were extracted from a non-standard sense
    // position (e.g. SATL returning "Unaligned Write Command" for all commands) and are unreliable.
    // A valid ATA response always has at least the READY bit set in Status. Return WARN_INCOMPLETE_RFTRS
    // to signal the caller that the state could not be reliably determined.
    if (ret == SUCCESS)
    {
        if (device->drive_info.lastCommandRTFRs.status & ATA_STATUS_BIT_READY)
        {
            if (functionCode == 0x0002)
            {
                *state = M_BytesTo2ByteValue(device->drive_info.lastCommandRTFRs.lbaLow,
                                             device->drive_info.lastCommandRTFRs.secCnt);
            }
            else if (functionCode == 0x0003)
            {
                *optionFlags = M_BytesTo2ByteValue(device->drive_info.lastCommandRTFRs.lbaLow,
                                                   device->drive_info.lastCommandRTFRs.secCnt);
            }
        }
        else
        {
            ret = WARN_INCOMPLETE_RFTRS;
        }
    }
    safe_free_aligned(&featureControlBuffer);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_SCT_Data_Table(const tDevice* M_NONNULL device,
                                                            uint16_t                 functionCode,
                                                            uint16_t                 tableID,
                                                            uint8_t* M_NONNULL       dataBuf,
                                                            uint32_t                 dataSize)
{
    eReturnValues ret = UNKNOWN;

    if (!dataBuf)
    {
        return BAD_PARAMETER;
    }
    // Action code
    dataBuf[0] = M_Byte0(SCT_DATA_TABLES);
    dataBuf[1] = M_Byte1(SCT_DATA_TABLES);
    // Function code
    dataBuf[2] = M_Byte0(functionCode);
    dataBuf[3] = M_Byte1(functionCode);
    // Table ID
    dataBuf[4] = M_Byte0(tableID);
    dataBuf[5] = M_Byte1(tableID);

    ret = send_ATA_SCT_Command(device, dataBuf, LEGACY_DRIVE_SEC_SIZE, false);

    if (ret == SUCCESS)
    {
        if (functionCode == 0x0001)
        {
            // now read the log that tells us the table we requested
            explicit_zeroes(dataBuf, dataSize); // clear the buffer before we read in data since we are done
                                                // with what we had to send to the drive
            ret = send_ATA_SCT_Data_Transfer(device, XFER_DATA_IN, dataBuf, dataSize);
        }
        // else we need to add functionality since something new was added to the spec
    }
    return ret;
}

M_PARAM_RW(1)
M_NONNULL_IF_NONZERO_PARAM(5, 6)
M_PARAM_RO_SIZE(5, 6)
static M_INLINE eReturnValues send_ATA_Download_Microcode_Cmd_impl(tDevice* M_NONNULL         device,
                                                                   eDownloadMicrocodeFeatures subCommand,
                                                                   uint16_t                   blockCount,
                                                                   uint16_t                   bufferOffset,
                                                                   uint8_t* M_NULLABLE        pData,
                                                                   uint32_t                   dataLen,
                                                                   bool                       firstSegment,
                                                                   bool                       lastSegment,
                                                                   uint32_t                   timeoutSeconds)
{
    eReturnValues ret      = NOT_SUPPORTED;
    bool          dmaRetry = false;
    if (get_tDevice_ATA_DMA_Mode(device) != ATA_DMA_MODE_NO_DMA &&
        device->drive_info.ata_Options.downloadMicrocodeDMASupported)
    {
        ret = ata_Download_Microcode(device, subCommand, blockCount, bufferOffset, true, pData, dataLen, firstSegment,
                                     lastSegment, timeoutSeconds);
        if (ret == SUCCESS)
        {
            return ret;
        }
        else
        {
            // Checking for illegal request, invalid field in CDB since this is what we've seen reported when DMA
            // commands are not supported.
            if (is_Invalid_Field_In_CDB(device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN))
            {
                // turn off DMA mode
                dmaRetry                                                     = true;
                device->drive_info.ata_Options.downloadMicrocodeDMASupported = false;
            }
            else
            {
                // we likely had a failure not related to DMA mode command, so return the error
                return ret;
            }
        }
    }
    ret = ata_Download_Microcode(device, subCommand, blockCount, bufferOffset, false, pData, dataLen, firstSegment,
                                 lastSegment, timeoutSeconds);
    if (dmaRetry && ret != SUCCESS)
    {
        // this means something else is wrong, and it's not the DMA mode, so we can turn it back on
        device->drive_info.ata_Options.downloadMicrocodeDMASupported = true;
    }
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_Download_Microcode_Cmd(const tDevice* M_NONNULL   device,
                                                                    eDownloadMicrocodeFeatures subCommand,
                                                                    uint16_t                   blockCount,
                                                                    uint16_t                   bufferOffset,
                                                                    uint8_t* M_NONNULL         pData,
                                                                    uint32_t                   dataLen,
                                                                    bool                       firstSegment,
                                                                    bool                       lastSegment,
                                                                    uint32_t                   timeoutSeconds)
{
    return send_ATA_Download_Microcode_Cmd_impl(M_CONST_CAST(tDevice*, device), subCommand, blockCount, bufferOffset,
                                                pData, dataLen, firstSegment, lastSegment, timeoutSeconds);
}

M_PARAM_RW(1)
M_PARAM_RO_SIZE(4, 5)
static M_INLINE eReturnValues send_ATA_Trusted_Send_Cmd_impl(tDevice* M_NONNULL device,
                                                             uint8_t            securityProtocol,
                                                             uint16_t           securityProtocolSpecific,
                                                             uint8_t* M_NONNULL ptrData,
                                                             uint32_t           dataSize)
{
    eReturnValues ret           = NOT_SUPPORTED;
    bool          dmaRetry      = false;
    static bool   dmaTrustedCmd = true;
    if (get_tDevice_ATA_DMA_Mode(device) != ATA_DMA_MODE_NO_DMA && dmaTrustedCmd &&
        device->drive_info.ata_Options.dmaSupported)
    {
        ret = ata_Trusted_Send(device, true, securityProtocol, securityProtocolSpecific, ptrData, dataSize);
        if (ret == SUCCESS)
        {
            return ret;
        }
        else
        {
            // Checking for illegal request, invalid field in CDB since this is what we've seen reported when DMA
            // commands are not supported.
            if (is_Invalid_Field_In_CDB(device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN))
            {
                // turn off DMA mode
                dmaRetry      = true;
                dmaTrustedCmd = false;
            }
            else
            {
                // we likely had a failure not related to DMA mode command, so return the error
                return ret;
            }
        }
    }
    ret = ata_Trusted_Send(device, false, securityProtocol, securityProtocolSpecific, ptrData, dataSize);
    if (dmaRetry && ret != SUCCESS)
    {
        // this means something else is wrong, and it's not the DMA mode, so we can turn it back on
        dmaTrustedCmd = true;
    }
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_Trusted_Send_Cmd(const tDevice* M_NONNULL device,
                                                              uint8_t                  securityProtocol,
                                                              uint16_t                 securityProtocolSpecific,
                                                              uint8_t* M_NONNULL       ptrData,
                                                              uint32_t                 dataSize)
{
    return send_ATA_Trusted_Send_Cmd_impl(M_CONST_CAST(tDevice*, device), securityProtocol, securityProtocolSpecific,
                                          ptrData, dataSize);
}

M_PARAM_RW(1)
M_PARAM_RW_SIZE(4, 5)
static M_INLINE eReturnValues send_ATA_Trusted_Receive_Cmd_impl(tDevice* M_NONNULL device,
                                                                uint8_t            securityProtocol,
                                                                uint16_t           securityProtocolSpecific,
                                                                uint8_t* M_NONNULL ptrData,
                                                                uint32_t           dataSize)
{
    eReturnValues ret           = NOT_SUPPORTED;
    bool          dmaRetry      = false;
    static bool   dmaTrustedCmd = true;
    if (get_tDevice_ATA_DMA_Mode(device) != ATA_DMA_MODE_NO_DMA && dmaTrustedCmd &&
        device->drive_info.ata_Options.dmaSupported)
    {
        ret = ata_Trusted_Receive(device, true, securityProtocol, securityProtocolSpecific, ptrData, dataSize);
        if (ret == SUCCESS)
        {
            return ret;
        }
        else
        {
            // Checking for illegal request, invalid field in CDB since this is what we've seen reported when DMA
            // commands are not supported.
            if (is_Invalid_Field_In_CDB(device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN))
            {
                // turn off DMA mode
                dmaRetry      = true;
                dmaTrustedCmd = false;
            }
            else
            {
                // we likely had a failure not related to DMA mode command, so return the error
                return ret;
            }
        }
    }
    ret = ata_Trusted_Receive(device, false, securityProtocol, securityProtocolSpecific, ptrData, dataSize);
    if (dmaRetry && ret != SUCCESS)
    {
        // this means something else is wrong, and it's not the DMA mode, so we can turn it back on
        dmaTrustedCmd = true;
    }
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_Trusted_Receive_Cmd(const tDevice* M_NONNULL device,
                                                                 uint8_t                  securityProtocol,
                                                                 uint16_t                 securityProtocolSpecific,
                                                                 uint8_t* M_NONNULL       ptrData,
                                                                 uint32_t                 dataSize)
{
    explicit_zeroes(ptrData, dataSize);
    return send_ATA_Trusted_Receive_Cmd_impl(M_CONST_CAST(tDevice*, device), securityProtocol, securityProtocolSpecific,
                                             ptrData, dataSize);
}

M_PARAM_RW(1)
M_PARAM_RW(2)
static M_INLINE eReturnValues send_ATA_Read_Buffer_Cmd_impl(tDevice* M_NONNULL device, uint8_t* M_NONNULL ptrData)
{
    eReturnValues ret      = NOT_SUPPORTED;
    bool          dmaRetry = false;
    if (get_tDevice_ATA_DMA_Mode(device) != ATA_DMA_MODE_NO_DMA &&
        device->drive_info.ata_Options.readBufferDMASupported)
    {
        ret = ata_Read_Buffer(device, ptrData, true);
        if (ret == SUCCESS)
        {
            return ret;
        }
        else
        {
            // Checking for illegal request, invalid field in CDB since this is what we've seen reported when DMA
            // commands are not supported.
            if (is_Invalid_Field_In_CDB(device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN))
            {
                // turn off DMA mode
                dmaRetry                                              = true;
                device->drive_info.ata_Options.readBufferDMASupported = false;
            }
            else
            {
                // we likely had a failure not related to DMA mode command, so return the error
                return ret;
            }
        }
    }
    ret = ata_Read_Buffer(device, ptrData, false);
    if (dmaRetry && ret != SUCCESS)
    {
        // this means something else is wrong, and it's not the DMA mode, so we can turn it back on
        device->drive_info.ata_Options.readBufferDMASupported = true;
    }
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_Read_Buffer_Cmd(const tDevice* M_NONNULL device,
                                                             uint8_t* M_NONNULL       ptrData)
{
    explicit_zeroes(ptrData, LEGACY_DRIVE_SEC_SIZE);
    return send_ATA_Read_Buffer_Cmd_impl(M_CONST_CAST(tDevice*, device), ptrData);
}

M_PARAM_RW(1)
M_PARAM_RO(2)
static M_INLINE eReturnValues send_ATA_Write_Buffer_Cmd_impl(tDevice* M_NONNULL device, uint8_t* M_NONNULL ptrData)
{
    eReturnValues ret      = NOT_SUPPORTED;
    bool          dmaRetry = false;
    if (get_tDevice_ATA_DMA_Mode(device) != ATA_DMA_MODE_NO_DMA &&
        device->drive_info.ata_Options.writeBufferDMASupported)
    {
        ret = ata_Write_Buffer(device, ptrData, true);
        if (ret == SUCCESS)
        {
            return ret;
        }
        else
        {
            // Checking for illegal request, invalid field in CDB since this is what we've seen reported when DMA
            // commands are not supported.
            if (is_Invalid_Field_In_CDB(device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN))
            {
                // turn off DMA mode
                dmaRetry                                               = true;
                device->drive_info.ata_Options.writeBufferDMASupported = false;
            }
            else
            {
                // we likely had a failure not related to DMA mode command, so return the error
                return ret;
            }
        }
    }
    ret = ata_Write_Buffer(device, ptrData, false);
    if (dmaRetry && ret != SUCCESS)
    {
        // this means something else is wrong, and it's not the DMA mode, so we can turn it back on
        device->drive_info.ata_Options.writeBufferDMASupported = true;
    }
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_Write_Buffer_Cmd(const tDevice* M_NONNULL device,
                                                              uint8_t* M_NONNULL       ptrData)
{
    return send_ATA_Write_Buffer_Cmd_impl(M_CONST_CAST(tDevice*, device), ptrData);
}

M_PARAM_RW(1)
M_PARAM_RW_SIZE(7, 8)
static M_INLINE eReturnValues send_ATA_Read_Stream_Cmd_impl(tDevice* M_NONNULL device,
                                                            uint8_t            streamID,
                                                            bool               notSequential,
                                                            bool               readContinuous,
                                                            uint8_t            commandCCTL,
                                                            uint64_t           LBA,
                                                            uint8_t* M_NONNULL ptrData,
                                                            uint32_t           dataSize)
{
    eReturnValues ret       = NOT_SUPPORTED;
    bool          dmaRetry  = false;
    static bool   streamDMA = true;
    if (get_tDevice_ATA_DMA_Mode(device) != ATA_DMA_MODE_NO_DMA && streamDMA &&
        device->drive_info.ata_Options.dmaSupported)
    {
        ret = ata_Read_Stream_Ext(device, true, streamID, notSequential, readContinuous, commandCCTL, LBA, ptrData,
                                  dataSize);
        if (ret == SUCCESS)
        {
            return ret;
        }
        else
        {
            // Checking for illegal request, invalid field in CDB since this is what we've seen reported when DMA
            // commands are not supported.
            if (is_Invalid_Field_In_CDB(device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN))
            {
                // turn off DMA mode
                dmaRetry  = true;
                streamDMA = false;
            }
            else
            {
                // we likely had a failure not related to DMA mode command, so return the error
                return ret;
            }
        }
    }
    ret = ata_Read_Stream_Ext(device, false, streamID, notSequential, readContinuous, commandCCTL, LBA, ptrData,
                              dataSize);
    if (dmaRetry && ret != SUCCESS)
    {
        // this means something else is wrong, and it's not the DMA mode, so we can turn it back on
        streamDMA = true;
    }
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_Read_Stream_Cmd(const tDevice* M_NONNULL device,
                                                             uint8_t                  streamID,
                                                             bool                     notSequential,
                                                             bool                     readContinuous,
                                                             uint8_t                  commandCCTL,
                                                             uint64_t                 LBA,
                                                             uint8_t* M_NONNULL       ptrData,
                                                             uint32_t                 dataSize)
{
    explicit_zeroes(ptrData, dataSize);
    return send_ATA_Read_Stream_Cmd_impl(M_CONST_CAST(tDevice*, device), streamID, notSequential, readContinuous,
                                         commandCCTL, LBA, ptrData, dataSize);
}

M_PARAM_RW(1)
M_PARAM_RO_SIZE(7, 8)
static M_INLINE eReturnValues send_ATA_Write_Stream_Cmd_impl(tDevice* M_NONNULL device,
                                                             uint8_t            streamID,
                                                             bool               flush,
                                                             bool               writeContinuous,
                                                             uint8_t            commandCCTL,
                                                             uint64_t           LBA,
                                                             uint8_t* M_NONNULL ptrData,
                                                             uint32_t           dataSize)
{
    eReturnValues ret       = NOT_SUPPORTED;
    bool          dmaRetry  = false;
    static bool   streamDMA = true;
    if (get_tDevice_ATA_DMA_Mode(device) != ATA_DMA_MODE_NO_DMA && streamDMA &&
        device->drive_info.ata_Options.dmaSupported)
    {
        ret = ata_Write_Stream_Ext(device, true, streamID, flush, writeContinuous, commandCCTL, LBA, ptrData, dataSize);
        if (ret == SUCCESS)
        {
            return ret;
        }
        else
        {
            // Checking for illegal request, invalid field in CDB since this is what we've seen reported when DMA
            // commands are not supported.
            if (is_Invalid_Field_In_CDB(device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN))
            {
                // turn off DMA mode
                dmaRetry  = true;
                streamDMA = false;
            }
            else
            {
                // we likely had a failure not related to DMA mode command, so return the error
                return ret;
            }
        }
    }
    ret = ata_Write_Stream_Ext(device, false, streamID, flush, writeContinuous, commandCCTL, LBA, ptrData, dataSize);
    if (dmaRetry && ret != SUCCESS)
    {
        // this means something else is wrong, and it's not the DMA mode, so we can turn it back on
        streamDMA = true;
    }
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues send_ATA_Write_Stream_Cmd(const tDevice* M_NONNULL device,
                                                              uint8_t                  streamID,
                                                              bool                     flush,
                                                              bool                     writeContinuous,
                                                              uint8_t                  commandCCTL,
                                                              uint64_t                 LBA,
                                                              uint8_t* M_NONNULL       ptrData,
                                                              uint32_t                 dataSize)
{
    return send_ATA_Write_Stream_Cmd_impl(M_CONST_CAST(tDevice*, device), streamID, flush, writeContinuous, commandCCTL,
                                          LBA, ptrData, dataSize);
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_8_Bit_Data_Transfers(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_8_BIT_DATA_TRANSFERS, RESERVED, RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_8_BIT_DATA_TRANSFERS, RESERVED, RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Volatile_Write_Cache(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_VOLATILE_WRITE_CACHE, RESERVED, RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_VOLATILE_WRITE_CACHE, RESERVED, RESERVED, RESERVED, RESERVED);
    }
}

#define ATA_SF_TRANS_MODE_BIT_HI 2
#define ATA_SF_TRANS_MODE_BIT_LO 0
OPENSEA_TRANSPORT_API eReturnValues ata_SF_Set_Transfer_Mode(const tDevice* M_NONNULL      device,
                                                             eSetTransferModeTransferModes type,
                                                             uint8_t                       mode)
{
    uint8_t modeEncoded = M_STATIC_CAST(uint8_t, type);
    switch (type)
    {
    case SF_TRANSFER_MODE_PIO_DEFAULT:
        modeEncoded = UINT8_C(0);
        break;
    case SF_TRANSFER_MODE_PIO_DEFAULT_DISABLE_IORDY:
        modeEncoded = UINT8_C(1);
        break;
    case SF_TRANSFER_MODE_FLOW_CONTROL:
    case SF_TRANSFER_MODE_SINGLE_WORD_DMA:
    case SF_TRANSFER_MODE_MULTI_WORD_DMA:
    case SF_TRANSFER_MODE_ULTRA_DMA:
        modeEncoded |= get_bit_range_uint8(mode, ATA_SF_TRANS_MODE_BIT_HI, ATA_SF_TRANS_MODE_BIT_LO);
        break;
    case SF_TRANSFER_MODE_RESERVED:
        break;
    }
    return ata_Set_Features(device, SF_SET_TRANSFER_MODE, modeEncoded, RESERVED, RESERVED, RESERVED);
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Auto_Defect_Reassignment(const tDevice* M_NONNULL device,
                                                                    eSimpleATAFeat           state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_ALL_AUTOMATIC_DEFECT_REASSIGNMENT, RESERVED, RESERVED, RESERVED,
                                RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_ALL_AUTOMATIC_DEFECT_REASSIGNMENT, RESERVED, RESERVED, RESERVED,
                                RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_APM(const tDevice* M_NONNULL device, eSimpleATAFeat state, uint8_t level)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_APM_FEATURE, level, RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_APM_FEATURE, RESERVED, RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_PUIS(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_PUIS_FEATURE, RESERVED, RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_PUIS_FEATURE, RESERVED, RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_PUIS_Spinup(const tDevice* M_NONNULL device)
{
    return ata_Set_Features(device, SF_PUIS_DEVICE_SPIN_UP, RESERVED, RESERVED, RESERVED, RESERVED);
}

// address offset reserved boot area method technical report.
// identify word 83, bit 7
// identify word 86, bit 7
OPENSEA_TRANSPORT_API eReturnValues ata_SF_Address_Offset_Boot_Area(const tDevice* M_NONNULL device,
                                                                    eSimpleATAFeat           state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_ADDRESS_OFFSET_RESERVED_BOOT_AREA_METHOD_TECH_REPORT, RESERVED,
                                RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_ADDRESS_OFFSET_RESERVED_BOOT_AREA_METHOD_TECH_REPORT, RESERVED,
                                RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_CFA_Power_Mode1(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_CFA_POWER_MODE1, RESERVED, RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_CFA_POWER_MODE_1, RESERVED, RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Write_Read_Verify(const tDevice* M_NONNULL device,
                                                             eSimpleATAFeat           state,
                                                             eWRVMode                 wrvmode,
                                                             uint8_t                  sectorsX1024)
{
    if (state == ATA_SF_ENABLE)
    {
        if (wrvmode != ATA_WRV_MODE_USER)
        {
            sectorsX1024 = UINT8_C(0);
        }
        return ata_Set_Features(device, SF_ENABLE_WRITE_READ_VERIFY_FEATURE, sectorsX1024,
                                M_STATIC_CAST(uint8_t, wrvmode), RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_WRITE_READ_VERIFY_FEATURE, RESERVED, RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_DLC(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_DEVICE_LIFE_CONTROL, RESERVED, RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_DEVICE_LIFE_CONTROL, RESERVED, RESERVED, RESERVED, RESERVED);
    }
}

// TODO: CDL feature here

OPENSEA_TRANSPORT_API eReturnValues ata_SF_SATA_Nonzero_Buffer_Offsets(const tDevice* M_NONNULL device,
                                                                       eSimpleATAFeat           state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_SATA_FEATURE, SATA_FEATURE_NONZERO_BUFFER_OFFSETS, RESERVED, RESERVED,
                                RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_SATA_FEATURE, SATA_FEATURE_NONZERO_BUFFER_OFFSETS, RESERVED,
                                RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_SATA_DMA_Setup_Auto_Activate_Optimization(const tDevice* M_NONNULL device,
                                                                                     eSimpleATAFeat           state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_SATA_FEATURE, SATA_FEATURE_DMA_SETUP_FIS_AUTO_ACTIVATE, RESERVED,
                                RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_SATA_FEATURE, SATA_FEATURE_DMA_SETUP_FIS_AUTO_ACTIVATE, RESERVED,
                                RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_SATA_Dev_Initiated_Power_State_Transitions(const tDevice* M_NONNULL device,
                                                                                      eSimpleATAFeat           state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_SATA_FEATURE,
                                SATA_FEATURE_DEVICE_INITIATED_INTERFACE_POWER_STATE_TRANSITIONS, RESERVED, RESERVED,
                                RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_SATA_FEATURE,
                                SATA_FEATURE_DEVICE_INITIATED_INTERFACE_POWER_STATE_TRANSITIONS, RESERVED, RESERVED,
                                RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_SATA_Guaranteed_In_Order_Data_Delivery(const tDevice* M_NONNULL device,
                                                                                  eSimpleATAFeat           state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_SATA_FEATURE, SATA_FEATURE_GUARANTEED_IN_ORDER_DATA_DELIVERY,
                                RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_SATA_FEATURE, SATA_FEATURE_GUARANTEED_IN_ORDER_DATA_DELIVERY,
                                RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_SATA_Asynchronous_Notification(const tDevice* M_NONNULL device,
                                                                          eSimpleATAFeat           state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_SATA_FEATURE, SATA_FEATURE_ASYNCHRONOUS_NOTIFICATION, RESERVED,
                                RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_SATA_FEATURE, SATA_FEATURE_ASYNCHRONOUS_NOTIFICATION, RESERVED,
                                RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_SATA_Software_Settings_Preservation(const tDevice* M_NONNULL device,
                                                                               eSimpleATAFeat           state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_SATA_FEATURE, SATA_FEATURE_SOFTWARE_SETTINGS_PRESERVATION, RESERVED,
                                RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_SATA_FEATURE, SATA_FEATURE_SOFTWARE_SETTINGS_PRESERVATION, RESERVED,
                                RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_SATA_Dev_Auto_Partial_To_Slumber_Transitions(const tDevice* M_NONNULL device,
                                                                                        eSimpleATAFeat           state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_SATA_FEATURE,
                                SATA_FEATURE_DEVICE_AUTOMATIC_PARTIAL_TO_SLUMBER_TRANSITIONS, RESERVED, RESERVED,
                                RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_SATA_FEATURE,
                                SATA_FEATURE_DEVICE_AUTOMATIC_PARTIAL_TO_SLUMBER_TRANSITIONS, RESERVED, RESERVED,
                                RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_SATA_Hardware_Feature_Control(const tDevice* M_NONNULL     device,
                                                                         eSimpleATAFeat               state,
                                                                         eSATAHardwareFeaturesControl feature)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_SATA_FEATURE, SATA_FEATURE_ENABLE_HARDWARE_FEATURE_CONTROL,
                                M_Byte0(M_STATIC_CAST(uint16_t, feature)), M_Byte1(M_STATIC_CAST(uint16_t, feature)), RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_SATA_FEATURE, SATA_FEATURE_ENABLE_HARDWARE_FEATURE_CONTROL,
                                M_Byte0(M_STATIC_CAST(uint16_t, feature)), M_Byte1(M_STATIC_CAST(uint16_t, feature)), RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_SATA_Dev_Sleep(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_SATA_FEATURE, SATA_FEATURE_ENABLE_DISABLE_DEVICE_SLEEP, RESERVED,
                                RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_SATA_FEATURE, SATA_FEATURE_ENABLE_DISABLE_DEVICE_SLEEP, RESERVED,
                                RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_SATA_Hybrid_Information(const tDevice* M_NONNULL device,
                                                                   eSimpleATAFeat           state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_SATA_FEATURE, SATA_FEATURE_ENABLE_DISABLE_HYBRID_INFORMATION,
                                RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_SATA_FEATURE, SATA_FEATURE_ENABLE_DISABLE_HYBRID_INFORMATION,
                                RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_SATA_Power_Disable(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_SATA_FEATURE, SATA_FEATURE_ENABLE_DISABLE_POWER_DISABLE, RESERVED,
                                RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_SATA_FEATURE, SATA_FEATURE_ENABLE_DISABLE_POWER_DISABLE, RESERVED,
                                RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_TLC_Set_CCTL(const tDevice* M_NONNULL device, uint8_t timeLimit)
{
    return ata_Set_Features(device, SF_TLC_SET_CCTL, timeLimit, RESERVED, RESERVED, RESERVED);
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_TLC_Set_Error_Handling(const tDevice* M_NONNULL device,
                                                                  eTLCErrorHandling        handling)
{
    return ata_Set_Features(device, SF_TLC_SET_CCTL, handling, RESERVED, RESERVED, RESERVED);
}

// TODO: Return outputs from this command's enable completion
OPENSEA_TRANSPORT_API eReturnValues ata_SF_Media_Status_Notification(const tDevice* M_NONNULL device,
                                                                     eSimpleATAFeat           state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_MEDIA_STATUS_NOTIFICATION, RESERVED, RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_MEDIA_STATUS_NOTIFICATION, RESERVED, RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Retries(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_RETRIES, RESERVED, RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_RETRY, RESERVED, RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Free_Fall_Control(const tDevice* M_NONNULL device,
                                                             eSimpleATAFeat           state,
                                                             uint8_t                  sensitivity)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_FREE_FALL_CONTROL_FEATURE, sensitivity, RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_FREE_FALL_CONTROL_FEATURE, RESERVED, RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_AAM(const tDevice* M_NONNULL device, eSimpleATAFeat state, uint8_t level)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_AUTOMATIC_ACOUSTIC_MANAGEMENT_FEATURE, level, RESERVED, RESERVED,
                                RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_AUTOMATIC_ACOUSTIC_MANAGEMENT, RESERVED, RESERVED, RESERVED,
                                RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Set_Max_Host_Interface_Sector_Times(const tDevice* M_NONNULL device,
                                                                               uint16_t                 typicalPIOTime,
                                                                               uint16_t                 typicalDMATime)
{
    return ata_Set_Features(device, SF_MAXIMUM_HOST_INTERFACE_SECTOR_TIMES, M_Byte0(typicalPIOTime),
                            M_Byte1(typicalPIOTime), M_Byte0(typicalDMATime), M_Byte1(typicalDMATime));
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_VU_ECC_Bytes_Long_Cmds(const tDevice* M_NONNULL device,
                                                                  eSimpleATAFeat           state,
                                                                  uint8_t                  bytes)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_LEGACY_SET_VENDOR_SPECIFIC_ECC_BYTES_FOR_READ_WRITE_LONG, bytes, RESERVED,
                                RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_LEGACY_SET_4_BYTES_ECC_FOR_READ_WRITE_LONG, RESERVED, RESERVED, RESERVED,
                                RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Set_Rate_Basis(const tDevice* M_NONNULL device, uint8_t basis)
{
    return ata_Set_Features(device, SF_SET_RATE_BASIS, basis, RESERVED, RESERVED, RESERVED);
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Revert_To_Defaults(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_REVERTING_TO_POWER_ON_DEFAULTS, RESERVED, RESERVED, RESERVED,
                                RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_REVERTING_TO_POWERON_DEFAULTS, RESERVED, RESERVED, RESERVED,
                                RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Sense_Data_Reporting(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    return ata_Set_Features(device, SF_ENABLE_DISABLE_SENSE_DATA_REPORTING_FEATURE, state, RESERVED, RESERVED,
                            RESERVED);
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Sense_Data_Reporting_Successful_NCQ(const tDevice* M_NONNULL device,
                                                                               eSimpleATAFeat           state)
{
    return ata_Set_Features(device, SF_ENABLE_DISABLE_SENSE_DATA_RETURN_FOR_SUCCESSFUL_NCQ_COMMANDS, state, RESERVED,
                            RESERVED, RESERVED);
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_LPS_Alignment_Error_Reporting_CTL(const tDevice* M_NONNULL  device,
                                                                             eLPSErrorReportingControl state)
{
    return ata_Set_Features(device, SF_LONG_PHYSICAL_SECTOR_ALIGNMENT_ERROR_REPORTING, state, RESERVED, RESERVED,
                            RESERVED);
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_EPC_Restore_Power_Condition_Settings(const tDevice* M_NONNULL device,
                                                                                uint8_t powerConditionID,
                                                                                bool    defaultBit,
                                                                                bool    save)
{
    eReturnValues ret   = UNKNOWN;
    uint8_t       lbaLo = EPC_RESTORE_POWER_CONDITION_SETTINGS;
    if (defaultBit)
    {
        lbaLo |= BIT6;
    }
    if (save)
    {
        lbaLo |= BIT4;
    }
    ret = ata_Set_Features(device, SF_EXTENDED_POWER_CONDITIONS, powerConditionID, lbaLo, RESERVED, RESERVED);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_EPC_Go_To_Power_Condition(const tDevice* M_NONNULL device,
                                                                     uint8_t                  powerConditionID,
                                                                     bool                     delayedEntry,
                                                                     bool                     holdPowerCondition)
{
    eReturnValues ret   = UNKNOWN;
    uint8_t       lbaLo = EPC_GO_TO_POWER_CONDITION;
    uint16_t      lbaHi = UINT16_C(0);
    if (delayedEntry)
    {
        lbaHi |= BIT9;
    }
    if (holdPowerCondition)
    {
        lbaHi |= BIT8;
    }
    ret = ata_Set_Features(device, SF_EXTENDED_POWER_CONDITIONS, powerConditionID, lbaLo, RESERVED, lbaHi);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_EPC_Set_Power_Condition_Timer(const tDevice* M_NONNULL device,
                                                                         uint8_t                  powerConditionID,
                                                                         uint16_t                 timerValue,
                                                                         bool                     timerUnits,
                                                                         bool                     enable,
                                                                         bool                     save)
{
    eReturnValues ret    = UNKNOWN;
    uint8_t       lbaLo  = EPC_SET_POWER_CONDITION_TIMER;
    uint8_t       lbaMid = M_Byte0(timerValue);
    uint16_t      lbaHi  = M_Byte1(timerValue);
    if (save)
    {
        lbaLo |= BIT4;
    }
    if (enable)
    {
        lbaLo |= BIT5;
    }
    if (timerUnits)
    {
        lbaLo |= BIT7;
    }
    ret = ata_Set_Features(device, SF_EXTENDED_POWER_CONDITIONS, powerConditionID, lbaLo, lbaMid, lbaHi);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_EPC_Set_Power_Condition_State(const tDevice* M_NONNULL device,
                                                                         uint8_t                  powerConditionID,
                                                                         bool                     enable,
                                                                         bool                     save)
{
    eReturnValues ret   = UNKNOWN;
    uint8_t       lbaLo = EPC_SET_POWER_CONDITION_STATE;
    if (save)
    {
        lbaLo |= BIT4;
    }
    if (enable)
    {
        lbaLo |= BIT5;
    }
    ret = ata_Set_Features(device, SF_EXTENDED_POWER_CONDITIONS, powerConditionID, lbaLo, RESERVED, RESERVED);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_EPC(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_EXTENDED_POWER_CONDITIONS, RESERVED, EPC_ENABLE_EPC_FEATURE_SET, RESERVED,
                                RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_EXTENDED_POWER_CONDITIONS, RESERVED, EPC_DISABLE_EPC_FEATURE_SET, RESERVED,
                                RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_EPC_Enable_EPC_Feature_Set(const tDevice* M_NONNULL device)
{
    return ata_SF_EPC(device, ATA_SF_ENABLE);
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_EPC_Disable_EPC_Feature_Set(const tDevice* M_NONNULL device)
{
    return ata_SF_EPC(device, ATA_SF_DISABLE);
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_EPC_Set_EPC_Power_Source(const tDevice* M_NONNULL device,
                                                                    uint8_t                  powerSource)
{
    return ata_Set_Features(device, SF_EXTENDED_POWER_CONDITIONS, get_bit_range_uint8(powerSource, 1, 0),
                            EPC_SET_EPC_POWER_SOURCE, RESERVED, RESERVED);
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_DSN(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_DISABLE_DSN_FEATURE, SF_DSN_ENABLE, RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_ENABLE_DISABLE_DSN_FEATURE, SF_DSN_DISABLE, RESERVED, RESERVED, RESERVED);
    }
}

// TODO: if IR is false, we need a way to set the command timeout
OPENSEA_TRANSPORT_API eReturnValues ata_SF_ABO(const tDevice* M_NONNULL device,
                                               eABOControl              control,
                                               bool                     ir,
                                               uint16_t                 timelimit)
{
    uint16_t lbahi = get_bit_range_uint16(M_STATIC_CAST(uint16_t, control), 2, 0) << 10;
    if (ir)
    {
        lbahi |= BIT9;
    }
    return ata_Set_Features(device, SF_ADVANCED_BACKGROUND_OPERATIONS_CONTROL, RESERVED, M_Byte0(timelimit),
                            M_Byte1(timelimit), lbahi);
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Set_Cache_Segments(const tDevice* M_NONNULL device, uint8_t sizeInSectors)
{
    return ata_Set_Features(device, SF_SET_CACHE_SEGMENTS, sizeInSectors, RESERVED, RESERVED, RESERVED);
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Read_Look_Ahead(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_READ_LOOK_AHEAD_FEATURE, RESERVED, RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_READ_LOOK_AHEAD_FEATURE, RESERVED, RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Release_Interrupt(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_RELEASE_INTERRUPT, RESERVED, RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_RELEASE_INTERRUPT, RESERVED, RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Service_Interrupt(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_SERVICE_INTERRUPT, RESERVED, RESERVED, RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_SERVICE_INTERRUPT, RESERVED, RESERVED, RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_DDT(const tDevice* M_NONNULL device, eSimpleATAFeat state)
{
    if (state == ATA_SF_ENABLE)
    {
        return ata_Set_Features(device, SF_ENABLE_DISABLE_DATA_TRANSFER_AFTER_ERROR_DETECTION, RESERVED, RESERVED,
                                RESERVED, RESERVED);
    }
    else
    {
        return ata_Set_Features(device, SF_DISABLE_DISABLE_DATA_TRANSFER_AFTER_ERROR_DETECTION, RESERVED, RESERVED,
                                RESERVED, RESERVED);
    }
}

OPENSEA_TRANSPORT_API eReturnValues ata_SF_Power_Consumption(const tDevice* M_NONNULL device,
                                                             bool                     restoreToDefault,
                                                             bool                     enableBit,
                                                             uint8_t                  activeLevelField,
                                                             uint8_t                  powerConsumptionIdentifier)
{
    uint8_t lbaMid = UINT8_C(0);
    if (enableBit)
    {
        lbaMid |= BIT2; // set enable bit
    }
    if (restoreToDefault)
    {
        lbaMid |= BIT3;
        return ata_Set_Features(device, SF_POWER_CONSUMPTION_CONTROL, RESERVED, RESERVED, lbaMid, RESERVED);
    }
    else
    {
        lbaMid |= get_bit_range_uint8(activeLevelField, 1, 0);
        return ata_Set_Features(device, SF_POWER_CONSUMPTION_CONTROL, RESERVED, powerConsumptionIdentifier, lbaMid,
                                RESERVED);
    }
}

OPENSEA_TRANSPORT_API bool read_ATA_String(uint8_t* M_NONNULL ptrRawATAStr,
                                           uint8_t            ataStringLength,
                                           char* M_NONNULL    outstr,
                                           size_t             outstrLen)
{
    bool success = false;

    if (ptrRawATAStr != M_NULLPTR && outstr != M_NULLPTR &&
        outstrLen >= (uint8_to_sizet(ataStringLength) + SIZE_T_C(1)))
    {
        for (size_t striter = SIZE_T_C(0); striter < (uint8_to_sizet(ataStringLength)); striter += SIZE_T_C(2))
        {
            if (!safe_isascii(M_STATIC_CAST(char, ptrRawATAStr[striter])) ||
                !safe_isprint(M_STATIC_CAST(char, ptrRawATAStr[striter])))
            {
                outstr[striter + SIZE_T_C(1)] = ' ';
            }
            else
            {
                outstr[striter + SIZE_T_C(1)] = M_STATIC_CAST(char, ptrRawATAStr[striter]);
            }
            if (!safe_isascii(M_STATIC_CAST(char, ptrRawATAStr[striter + SIZE_T_C(1)])) ||
                !safe_isprint(M_STATIC_CAST(char, ptrRawATAStr[striter + SIZE_T_C(1)])))
            {
                outstr[striter] = ' ';
            }
            else
            {
                outstr[striter] = M_STATIC_CAST(char, ptrRawATAStr[striter + SIZE_T_C(1)]);
            }
        }
        null_Terminate_String(outstr, outstrLen);
        success = true;
    }

    return success;
}

OPENSEA_TRANSPORT_API void fill_ATA_Strings_From_Identify_Data(uint8_t* M_NONNULL ptrIdentifyData,
                                                               char ataMN[M_NONNULL_ARRAY ATA_IDENTIFY_MN_LENGTH + 1],
                                                               char ataSN[M_NONNULL_ARRAY ATA_IDENTIFY_SN_LENGTH + 1],
                                                               char ataFW[M_NONNULL_ARRAY ATA_IDENTIFY_FW_LENGTH + 1])
{

    if (ptrIdentifyData != M_NULLPTR)
    {
        ptAtaIdentifyData idData  = C_CAST(ptAtaIdentifyData, ptrIdentifyData);
        bool              validSN = true;
        bool              validMN = true;
        bool              validFW = true;
        // check for valid strings (ATA-2 mentioned if these are set to zero, then they are not defined in the standards
        if (idData->Word010 == UINT16_C(0))
        {
            validSN = false;
        }
        if (idData->Word023 == UINT16_C(0))
        {
            validFW = false;
        }
        if (idData->Word027 == UINT16_C(0))
        {
            validFW = false;
        }
        // fill each buffer with data from ATA ID data
        DISABLE_NONNULL_COMPARE
        if (validSN && ataSN != M_NULLPTR)
        {
#if defined(SERIAL_NUM_LEN) && defined(ATA_IDENTIFY_SN_LENGTH) && ATA_IDENTIFY_SN_LENGTH == SERIAL_NUM_LEN
            uint16_t snLimit = SERIAL_NUM_LEN;
#else
            uint16_t snLimit = M_Min(SERIAL_NUM_LEN, ATA_IDENTIFY_SN_LENGTH);
#endif
            M_IGNORE_SAFE_ERRNO_CALL(
                safe_memset(ataSN, ATA_IDENTIFY_SN_LENGTH + 1, 0, snLimit + UINT16_C(1)),
                "Fixed bounds always match due to how SERIAL_NUM_LEN and ATA_IDENTIFY_SN_LENGTH are defined");
            if (read_ATA_String(M_REINTERPRET_CAST(uint8_t*, &idData->SerNum[0]), ATA_IDENTIFY_SN_LENGTH, ataSN,
                                ATA_IDENTIFY_SN_LENGTH + 1))
            {
                remove_Leading_And_Trailing_Whitespace_Len(ataSN, snLimit);
            }
        }
        if (validFW && ataFW != M_NULLPTR)
        {
#if defined(FW_REV_LEN) && defined(ATA_IDENTIFY_FW_LENGTH) && ATA_IDENTIFY_FW_LENGTH == FW_REV_LEN
            uint16_t fwLimit = FW_REV_LEN;
#else
            uint16_t fwLimit = M_Min(FW_REV_LEN, ATA_IDENTIFY_FW_LENGTH);
#endif
            M_IGNORE_SAFE_ERRNO_CALL(
                safe_memset(ataFW, ATA_IDENTIFY_FW_LENGTH + 1, 0, fwLimit + UINT16_C(1)),
                "Fixed bounds always match due to how FW_REV_LEN and ATA_IDENTIFY_FW_LENGTH are defined");
            if (read_ATA_String(M_REINTERPRET_CAST(uint8_t*, &idData->FirmVer[0]), ATA_IDENTIFY_FW_LENGTH, ataFW,
                                ATA_IDENTIFY_FW_LENGTH + 1))
            {
                remove_Leading_And_Trailing_Whitespace_Len(ataFW, fwLimit);
            }
        }
        if (validMN && ataMN != M_NULLPTR)
        {
#if defined(MODEL_NUM_LEN) && defined(ATA_IDENTIFY_MN_LENGTH) && ATA_IDENTIFY_MN_LENGTH == MODEL_NUM_LEN
            uint16_t mnLimit = MODEL_NUM_LEN;
#else
            uint16_t mnLimit = M_Min(MODEL_NUM_LEN, ATA_IDENTIFY_MN_LENGTH);
#endif
            M_IGNORE_SAFE_ERRNO_CALL(
                safe_memset(ataMN, ATA_IDENTIFY_MN_LENGTH + 1, 0, mnLimit + UINT16_C(1)),
                "Fixed bounds always match due to how MODEL_NUM_LEN and ATA_IDENTIFY_MN_LENGTH are defined");
            if (read_ATA_String(M_REINTERPRET_CAST(uint8_t*, &idData->ModelNum[0]), ATA_IDENTIFY_MN_LENGTH, ataMN,
                                ATA_IDENTIFY_MN_LENGTH + 1))
            {
                remove_Leading_And_Trailing_Whitespace_Len(ataMN, mnLimit);
            }
        }
        RESTORE_NONNULL_COMPARE
    }
}

M_PARAM_RW(1)
M_PARAM_RW_SIZE(2, 3)
static M_INLINE eReturnValues get_Identify_Data_impl(tDevice* M_NONNULL device,
                                                     uint8_t* M_NONNULL ptrData,
                                                     uint32_t           dataSize)
{
    eReturnValues ret = FAILURE;

    if (get_Device_DriveType(device) == ATAPI_DRIVE || get_Device_DriveType(device) == LEGACY_TAPE_DRIVE)
    {
        if (SUCCESS == ata_Identify_Packet_Device(device, ptrData, dataSize) && is_Buffer_Non_Zero(ptrData, dataSize))
        {
            ret = SUCCESS;
        }
    }
    else
    {
        if (SUCCESS == ata_Identify(device, ptrData, dataSize) && is_Buffer_Non_Zero(ptrData, dataSize))
        {
            ret = SUCCESS;
        }
        else if (ATA_DEVICE_TYPE_ATAPI == get_ATA_Device_Type_From_Signature(&device->drive_info.lastCommandRTFRs))
        {
            if (SUCCESS == ata_Identify_Packet_Device(device, ptrData, dataSize) &&
                is_Buffer_Non_Zero(ptrData, dataSize))
            {
                ret = SUCCESS;
                set_Device_DriveType(device, ATAPI_DRIVE);
            }
        }
    }
    print_tDevice_Return_Enum(device, "Get Identify Data", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues get_Identify_Data(const tDevice* M_NONNULL device,
                                                      uint8_t* M_NONNULL       ptrData,
                                                      uint32_t                 dataSize)
{
    explicit_zeroes(ptrData, dataSize);
    return get_Identify_Data_impl(M_CONST_CAST(tDevice*, device), ptrData, dataSize);
}

// Maps the retry selection to the legacy passthrough the identify retry ladder flips to;
// RETRY_NONE maps to ATA_PASSTHROUGH_UNKNOWN (the ladder gates on RETRY_NONE before this).
static ePassthroughType retry_Passthrough_Type(const eRetryPTType retryType)
{
    switch (retryType)
    {
        case RETRY_JMICRON:
            return ATA_PASSTHROUGH_JMICRON;
        case RETRY_IODATA:
            return ATA_PASSTHROUGH_IO_DATA;
        case RETRY_NEC:
            return ATA_PASSTHROUGH_NEC;
        case RETRY_NONE:
        default:
            return ATA_PASSTHROUGH_UNKNOWN;
    }
}

// This function attempts numerous workarounds to get working identify data (to work around SAT issues)
M_PARAM_RW(1)
static eReturnValues initial_Identify_Device(tDevice* M_NONNULL device)
{
    eReturnValues ret           = NOT_SUPPORTED;
    bool          noMoreRetries = false;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, iddata, LEGACY_DRIVE_SEC_SIZE);
    if ((get_Device_DriveType(device) == ATAPI_DRIVE || get_Device_DriveType(device) == LEGACY_TAPE_DRIVE ||
         get_Device_MediaType(device) == MEDIA_OPTICAL || get_Device_MediaType(device) == MEDIA_TAPE) &&
        !has_Reported_ID_Provenance(device) &&
        (device->drive_info.passThroughHacks.hackSources & PH_BY_OS_DISCOVERY) == PH_NONE)
    {
        // make sure we disable sending the A1h SAT CDB or we could accidentally send a "blank" command due to how most
        // of these devices receive commands under different OSs or through translators.
        // This exemption is granted only for a recognized identity (reported ID / adapter profile) or OS-discovery
        // knowledge. An unlisted USB adapter's fallback default (PH_BY_ADAPTER_DEFAULT) or an incidental probe/runtime
        // stamp must NOT count here: such devices still reach this point unidentified, and the A1h command (which most
        // optical/tape transports mis-read as a "blank"/erase) must stay disabled for them.
        set_Hack_ATA_A1_Never_Supported(device, true, PH_BY_PROBE);
    }
    do
    {
        noMoreRetries = true; // start with this to force exit in case of missing error handling
        ret           = get_Identify_Data(device, iddata, LEGACY_DRIVE_SEC_SIZE);
        if (ret != SUCCESS)
        {
            // First check the sense data to see if we got invalid operation code or invalid field in CDB before we
            // continue. If invalid field in CDB, then the opcode is supported, so try changing to TPSIU. Also try
            // turning check condition off if it is enabled. If invalid operation code try 16B command (if not already)
            //    If still invalid operation code AND is a USB interface it could be returning an incorrect sense code
            //    so try tpsiu to see if that works.
            if (is_Invalid_Field_In_CDB(device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN))
            {
                // Invalid Field in CDB
                // Most likely check condition, so check that first.
                // Then try TPSIU
                if (!has_Reported_ID_Provenance(device))
                {
                    if (device->drive_info.passThroughHacks.ataPTHacks.alwaysCheckConditionAvailable)
                    {
                        set_Hack_ATA_Always_Check_Condition_Available(device, false, PH_BY_PROBE);
                        noMoreRetries                                                                = false;
                    }
                    else if (!device->drive_info.passThroughHacks.ataPTHacks.a1NeverSupported)
                    {
                        set_Hack_ATA_A1_Never_Supported(device, true, PH_BY_PROBE);
                        noMoreRetries                                                   = false;
                    }
                    else if (!device->drive_info.passThroughHacks.ataPTHacks.alwaysUseTPSIUForSATPassthrough)
                    {
                        set_Hack_ATA_Always_Use_TPSIU_For_SAT_Passthrough(device, true, PH_BY_PROBE);
                        noMoreRetries                                                                  = false;
                    }
                }
            }
            else if (is_Invalid_Opcode(device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN))
            {
                // Invalid operation code.
                // This means CDB byte 0 is wrong, however a lot of USB adapters seem to do this when they just
                // don't like a field in the CDB. In this case first try the 16B command if we have not already.
                // Otherwise check if the check condition bit is set to remove. If not, just exit
                if (!has_Reported_ID_Provenance(device))
                {
                    if (!device->drive_info.passThroughHacks.ataPTHacks.a1NeverSupported)
                    {
                        set_Hack_ATA_A1_Never_Supported(device, true, PH_BY_PROBE);
                        noMoreRetries                                                   = false;
                    }
                    else if (get_Device_InterfaceType(device) == USB_INTERFACE &&
                             !device->drive_info.passThroughHacks.ataPTHacks.disableCheckCondition &&
                             device->drive_info.passThroughHacks.ataPTHacks.alwaysCheckConditionAvailable)
                    {
                        set_Hack_ATA_Always_Check_Condition_Available(device, false, PH_BY_PROBE);
                        noMoreRetries                                                                = false;
                    }
                    else if (device->drive_info.passThroughHacks.ataPTHacks.retryPassthroughType != RETRY_NONE &&
                             device->drive_info.passThroughHacks.passthroughType !=
                                 retry_Passthrough_Type(device->drive_info.passThroughHacks.ataPTHacks.retryPassthroughType))
                    {
                        set_Hack_Generic_Passthrough_Type(device, retry_Passthrough_Type(device->drive_info.passThroughHacks.ataPTHacks.retryPassthroughType),
                                                          PH_BY_PROBE);
                        noMoreRetries                                       = false;
                    }
                }
                else
                {
                    if (device->drive_info.passThroughHacks.ataPTHacks.retryPassthroughType != RETRY_NONE &&
                        device->drive_info.passThroughHacks.passthroughType !=
                            retry_Passthrough_Type(device->drive_info.passThroughHacks.ataPTHacks.retryPassthroughType))
                    {
                        set_Hack_Generic_Passthrough_Type(device, retry_Passthrough_Type(device->drive_info.passThroughHacks.ataPTHacks.retryPassthroughType),
                                                          PH_BY_PROBE);
                        noMoreRetries                                       = false;
                    }
                }
            }
            if (get_Device_InterfaceType(device) != IDE_INTERFACE)
            {
                // This can help prevent overwhelming some adapters when multiple commands fail causing unnecessary
                // delays Only when not IDE Interface since that is only set at the low-level when using a native ATA
                // passthrough. When in that situation, this would just cause a loop since we use the opensea software
                // translation
                scsi_Test_Unit_Ready(device, M_NULLPTR);
            }
        }
    } while (ret != SUCCESS && noMoreRetries == false);
    print_tDevice_Return_Enum(device, "Initial Identify Device", ret);
    return ret;
}

enum
{
    NOP_MAX_TESTS = 6
};

typedef struct sNOP_Test_Codes
{
    uint8_t  countTestVal;
    uint32_t lbaTestVal;
} sNOP_Test_Codes;

typedef enum eNOPCntTests
{
    ATA_NOP_CNT_TEST_1 = 0x5A,
    ATA_NOP_CNT_TEST_2 = 0xA5,
    ATA_NOP_CNT_TEST_3 = 0xC4,
    ATA_NOP_CNT_TEST_4 = 0x4C,
    ATA_NOP_CNT_TEST_5 = 0x2F,
    ATA_NOP_CNT_TEST_6 = 0xF2
} eNOPCntTests;

typedef enum eNOPLBATests
{
    ATA_NOP_LBA_TEST_1 = 0x4332211, // no 5 or A
    ATA_NOP_LBA_TEST_2 = 0x1223344, // no 5 or A
    ATA_NOP_LBA_TEST_3 = 0xFDEA876, // no C or 4
    ATA_NOP_LBA_TEST_4 = 0x678AEDF, // no C or 4
    ATA_NOP_LBA_TEST_5 = 0x5A7D9E3, // no 2 or F
    ATA_NOP_LBA_TEST_6 = 0x3E9D7A5  // no 2 or F
} eNOPLBATests;

// Extract NOP command result from the returned task file registers into a test code structure
static M_INLINE eReturnValues get_NOP_Result(const ataReturnTFRs* M_NONNULL result,
                                             sNOP_Test_Codes* M_NONNULL     nopResult)
{
    if (result == M_NULLPTR || nopResult == M_NULLPTR)
    {
        return BAD_PARAMETER;
    }

    // Extract COUNT from Sector Count register
    nopResult->countTestVal = result->secCnt;

    // Extract LBA from LBA registers (device nibble + lbaHi/lbaMid/lbaLow bytes)
    nopResult->lbaTestVal =
        M_BytesTo4ByteValue(M_Nibble0(result->device), result->lbaHi, result->lbaMid, result->lbaLow);

    return SUCCESS;
}

// tests the response from the NOP command to ensure we can handle weird reporting bugs.
// This sets some passthrough hacks flags for us that make it easy to check and handle what to do in specific cases.
static void test_Passthrough_Register_Response_NonData(tDevice* M_NONNULL device)
{
    // Note: NOP Supported is just the value of the bit in the standard response.
    // when it is true, there is higher confidence this test is correct.
    const sNOP_Test_Codes nopTests[NOP_MAX_TESTS] = {
        {M_STATIC_CAST(uint8_t, ATA_NOP_CNT_TEST_1), M_STATIC_CAST(uint32_t, ATA_NOP_LBA_TEST_1)},
        {M_STATIC_CAST(uint8_t, ATA_NOP_CNT_TEST_2), M_STATIC_CAST(uint32_t, ATA_NOP_LBA_TEST_2)},
        {M_STATIC_CAST(uint8_t, ATA_NOP_CNT_TEST_3), M_STATIC_CAST(uint32_t, ATA_NOP_LBA_TEST_3)},
        {M_STATIC_CAST(uint8_t, ATA_NOP_CNT_TEST_4), M_STATIC_CAST(uint32_t, ATA_NOP_LBA_TEST_4)},
        {M_STATIC_CAST(uint8_t, ATA_NOP_CNT_TEST_5), M_STATIC_CAST(uint32_t, ATA_NOP_LBA_TEST_5)},
        {M_STATIC_CAST(uint8_t, ATA_NOP_CNT_TEST_6), M_STATIC_CAST(uint32_t, ATA_NOP_LBA_TEST_6)},
    };
    ataReturnTFRs nopResults[NOP_MAX_TESTS];
    explicit_zeroes(&nopResults[0], sizeof(ataReturnTFRs) * NOP_MAX_TESTS);

    // If nopSupported is true and we get a correct response as we expect on the first try, then we
    // can stop the test and move on.
    // If nopSupported is false or the first result is not as expected, we need to try more cases to figure out
    // if it responding as we expect it to, or if a field is missing or misaligned to a different location.
    uint8_t successfulMatches    = 0;
    uint8_t brokenLBAResponses   = 0;
    uint8_t brokenCountResponses = 0;
    uint8_t swappedLBAResponses  = 0; // Count tests where LBA Lo and Hi bytes are consistently reversed
    // Count tests that return the libata-specific ASC/ASCQ 21/04 signature.
    // This is stronger evidence than the raw ABORTED status for this one translator bug,
    // because libata may return a non-standard response that still carries the same fixed
    // sense code across all NOP probes. We use that repeated signature to arm the
    // unaligned-write workaround even when the NOP command itself does not return ABORTED.
    uint8_t unalignedWriteResponses = 0;
    int     confidenceScore         = 0; // Track confidence in results (higher = more confident)

    // Print diagnostic info about SAT translator (helpful for debugging VPD issues)
    print_tDevice_Verbose_Formatted_String(
        device, VERBOSITY_COMMAND_VERBOSE, "NOP Test: SAT vendor='%s', product='%s'\n",
        device->drive_info.bridge_info.t10SATvendorID, device->drive_info.bridge_info.SATproductID);

    // Offset discovery variables - for handling register misalignment in sense data
    // This can occur in libATA, some RAID HBAs, and other SATL implementations
    uint8_t useAlternateOffsets = 0;
    int32_t countOffsetInResult = -1; // Will be discovered in first test if standard extraction fails
    int32_t lbaOffsetInResult   = -1; // Will be discovered for LBA Lo byte if standard extraction fails
    // TODO: Implement status/error offset discovery similar to COUNT if needed for workarounds
    // int32_t statusOffsetInResult = -1;
    // int32_t errorOffsetInResult = -1;

    // Initial confidence boost if NOP is supported by the device
    if (device->drive_info.ata_Options.nopSupported == true)
    {
        confidenceScore += 20;
    }

    for (int testNum = 0; testNum < NOP_MAX_TESTS; ++testNum)
    {
        bool countTestMatch = false;
        bool lbaTestMatch   = false;

        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "NOP Test %d: Sending COUNT=0x%02X, LBA=0x%08X\n", testNum,
                                               nopTests[testNum].countTestVal, nopTests[testNum].lbaTestVal);

        eReturnValues nopret = ata_NOP(device, ATA_NOP_RETURN_ABORTED, nopTests[testNum].countTestVal,
                                       nopTests[testNum].lbaTestVal, &nopResults[testNum]);

        senseDataFields nopSenseFields;
        get_Sense_Data_Fields(device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN, &nopSenseFields);
        if (nopSenseFields.validStructure && nopSenseFields.fixedFormat && nopSenseFields.scsiStatusCodes.asc == 0x21 &&
            nopSenseFields.scsiStatusCodes.ascq == 0x04)
        {
            ++unalignedWriteResponses;
        }

        // Track confidence: ABORTED is expected, other return values indicate unexpected behavior
        if (nopret == ABORTED)
        {
            confidenceScore += 5;
        }
        else
        {
            confidenceScore -= 10;
            print_tDevice_Verbose_Formatted_String(
                device, VERBOSITY_COMMAND_VERBOSE,
                "Test %d: NOP return was 0x%02X (expected ABORTED), triggering additional pattern analysis\n", testNum,
                nopret);
        }

        sNOP_Test_Codes result = {nopResults[testNum].secCnt,
                                  M_BytesTo4ByteValue(M_Nibble0(nopResults[testNum].device), nopResults[testNum].lbaHi,
                                                      nopResults[testNum].lbaMid, nopResults[testNum].lbaLow)};

        // Try standard extraction first
        uint8_t standardExtractionMatches = (result.countTestVal == nopTests[testNum].countTestVal) &&
                                            (result.lbaTestVal == nopTests[testNum].lbaTestVal);

        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "Test %d: Standard extraction - COUNT match=%d, LBA match=%d\n", testNum,
                                               (result.countTestVal == nopTests[testNum].countTestVal),
                                               (result.lbaTestVal == nopTests[testNum].lbaTestVal));

        // If standard extraction fails on first test, try to discover alternate offsets
        // This handles libATA, RAID HBAs, and other SATL implementations that put
        // registers in non-standard locations within the sense data
        if (!standardExtractionMatches && testNum == 0 && !useAlternateOffsets)
        {
            print_tDevice_Verbose_Formatted_String(
                device, VERBOSITY_COMMAND_VERBOSE,
                "Test %d: Standard extraction failed, scanning for COUNT pattern 0x%02X in result bytes...\n", testNum,
                nopTests[testNum].countTestVal);

            // Get a byte view of the result for pattern scanning
            uint8_t* resultBytes = (uint8_t*)&nopResults[testNum];

            // Scan through result structure looking for our COUNT test value
            for (size_t byteIdx = 0; byteIdx < sizeof(ataReturnTFRs); ++byteIdx)
            {
                if (resultBytes[byteIdx] == nopTests[testNum].countTestVal)
                {
                    countOffsetInResult = (int32_t)byteIdx;
                    print_tDevice_Verbose_Formatted_String(
                        device, VERBOSITY_COMMAND_VERBOSE,
                        "Test %d: Found COUNT pattern 0x%02X at offset %d in result\n", testNum,
                        nopTests[testNum].countTestVal, countOffsetInResult);
                    break;
                }
            }

            // If we found the COUNT, also try to discover LBA offset by scanning for LBA Lo byte
            if (countOffsetInResult >= 0)
            {
                uint8_t lbaLoExpected = M_Byte0(nopTests[testNum].lbaTestVal);
                print_tDevice_Verbose_Formatted_String(
                    device, VERBOSITY_COMMAND_VERBOSE,
                    "Test %d: Scanning for LBA Lo pattern 0x%02X in result bytes...\n", testNum, lbaLoExpected);

                // Scan through result for LBA Lo byte
                for (size_t byteIdx = 0; byteIdx < sizeof(ataReturnTFRs); ++byteIdx)
                {
                    if (resultBytes[byteIdx] == lbaLoExpected)
                    {
                        // Check if Mid and Hi bytes follow in expected pattern
                        uint8_t lbaMidExpected = M_Byte1(nopTests[testNum].lbaTestVal);
                        uint8_t lbaHiExpected  = M_Byte2(nopTests[testNum].lbaTestVal);

                        if (byteIdx + 2 < sizeof(ataReturnTFRs) && resultBytes[byteIdx + 1] == lbaMidExpected &&
                            resultBytes[byteIdx + 2] == lbaHiExpected)
                        {
                            lbaOffsetInResult = (int32_t)byteIdx;
                            print_tDevice_Verbose_Formatted_String(
                                device, VERBOSITY_COMMAND_VERBOSE,
                                "Test %d: Found LBA pattern (0x%02X 0x%02X 0x%02X) at offset %d in result\n", testNum,
                                lbaLoExpected, lbaMidExpected, lbaHiExpected, lbaOffsetInResult);
                            break;
                        }
                    }
                }
            }

            // If we found the COUNT, mark that we should use alternate offsets for remaining tests
            if (countOffsetInResult >= 0)
            {
                useAlternateOffsets = 1;
                confidenceScore += 15; // Bonus for discovering the corruption pattern
                print_tDevice_Verbose_Formatted_String(
                    device, VERBOSITY_COMMAND_VERBOSE,
                    "Test %d: Alternate offsets discovered - COUNT offset=%d, LBA offset=%d\n", testNum,
                    countOffsetInResult, lbaOffsetInResult);

                // Re-extract test 0's result using discovered offsets
                result.countTestVal = resultBytes[countOffsetInResult];
                if (lbaOffsetInResult >= 0)
                {
                    uint8_t lbaLo  = resultBytes[lbaOffsetInResult];
                    uint8_t lbaMid = resultBytes[lbaOffsetInResult + 1];
                    uint8_t lbaHi  = resultBytes[lbaOffsetInResult + 2];
                    result.lbaTestVal =
                        M_BytesTo4ByteValue(M_Nibble0(nopResults[testNum].device), lbaHi, lbaMid, lbaLo);
                }

                print_tDevice_Verbose_Formatted_String(
                    device, VERBOSITY_COMMAND_VERBOSE,
                    "Test %d: Re-extracted COUNT from offset %d = 0x%02X, LBA from offset %d = 0x%08X\n", testNum,
                    countOffsetInResult, result.countTestVal, lbaOffsetInResult, result.lbaTestVal);
            }
        }

        // Use discovered offsets if available (for tests 1-5)
        if (useAlternateOffsets && testNum > 0 && countOffsetInResult >= 0)
        {
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                   "Test %d: Using discovered offsets (COUNT=%d, LBA=%d)\n", testNum,
                                                   countOffsetInResult, lbaOffsetInResult);
            uint8_t* resultBytes    = (uint8_t*)&nopResults[testNum];
            uint8_t  extractedCount = resultBytes[countOffsetInResult];
            result.countTestVal     = extractedCount;

            if (lbaOffsetInResult >= 0)
            {
                uint8_t lbaLo     = resultBytes[lbaOffsetInResult];
                uint8_t lbaMid    = resultBytes[lbaOffsetInResult + 1];
                uint8_t lbaHi     = resultBytes[lbaOffsetInResult + 2];
                result.lbaTestVal = M_BytesTo4ByteValue(M_Nibble0(nopResults[testNum].device), lbaHi, lbaMid, lbaLo);
            }

            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                   "Test %d: Re-extracted COUNT from offset %d = 0x%02X (expected "
                                                   "0x%02X), LBA from offset %d = 0x%08X (expected 0x%08X)\n",
                                                   testNum, countOffsetInResult, extractedCount,
                                                   nopTests[testNum].countTestVal, lbaOffsetInResult, result.lbaTestVal,
                                                   nopTests[testNum].lbaTestVal);
        }

        if (result.countTestVal == nopTests[testNum].countTestVal)
        {
            countTestMatch = true;
        }
        else
        {
            ++brokenCountResponses;
        }
        if (result.lbaTestVal == nopTests[testNum].lbaTestVal)
        {
            lbaTestMatch = true;
        }
        else
        {
            // Check if this is a Lo/Hi byte swap rather than true zeroing/corruption
            // PMCS SATLs place ATA registers in sense data in big-endian order (Lo where Hi belongs)
            uint8_t expectedLo  = M_Byte0(nopTests[testNum].lbaTestVal);
            uint8_t expectedMid = M_Byte1(nopTests[testNum].lbaTestVal);
            uint8_t expectedHi  = M_Byte2(nopTests[testNum].lbaTestVal);
            if (nopResults[testNum].lbaLow == expectedHi && nopResults[testNum].lbaMid == expectedMid &&
                nopResults[testNum].lbaHi == expectedLo)
            {
                ++swappedLBAResponses;
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                       "Test %d: LBA Lo/Hi bytes are reversed (Lo=0x%02X got 0x%02X, "
                                                       "Hi=0x%02X got 0x%02X) - swap pattern detected\n",
                                                       testNum, expectedLo, nopResults[testNum].lbaLow, expectedHi,
                                                       nopResults[testNum].lbaHi);
            }
            else
            {
                ++brokenLBAResponses;
            }
        }
        if (countTestMatch == lbaTestMatch)
        {
            ++successfulMatches;
            // Both tests match (both passed or both failed) = consistent behavior
            if (countTestMatch && lbaTestMatch)
            {
                // Both matched in standard location = normal device
                confidenceScore += 5;
            }
            else
            {
                // Both failed consistently = pattern (either both corruption or other issue)
                confidenceScore += 3;
            }
            if (device->drive_info.ata_Options.nopSupported == true)
            {
                // We are confident that this result is correct and can move on with accepting
                // all other command responses.
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                       "NOP Test: EARLY EXIT - High confidence detected "
                                                       "(nopSupported=true, consistent results, confidence=%d)\n",
                                                       confidenceScore);
                print_tDevice_Verbose_String(
                    device, VERBOSITY_COMMAND_VERBOSE,
                    "NOP Test: Setting nonDataCountBroken=false, nonDataLBABroken=false, nonDataTest=ALLOW_ALL\n");
                flush_tDevice_Verbose_Stream(device);
                set_Hack_ATA_Non_Data_Count_Broken(device, false, PH_BY_PROBE);
                set_Hack_ATA_Non_Data_LBA_Broken(device, false, PH_BY_PROBE);
                set_Hack_ATA_Fixed_Sense_Hack(device, SAT_FIXED_SENSE_HACK_ANY_SENSE_ALLOWED, PH_BY_PROBE);
                device->drive_info.passThroughHacks.ataPTHacks.nonDataTest = ATA_NON_DATA_TEST_ALLOW_ALL;
                return;
            }
            else
            {
                // without this set, we have lower confidence in drive behavior nad need more testing to confirm the
                // behavior. if it continues to pass, we are good to go onwards and this device responds as we expect it
                // to.
            }
        }
        else
        {
            // something didn't response as expected.
            // Could be an HBA bug, or it could be fixed format sense data translation bug in SAT (unfortunately common)

            // We might be able to find the alternate locations for the response to use instead.
            senseDataFields senseFields;
            get_Sense_Data_Fields(device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN, &senseFields);
            if (senseFields.fixedFormat)
            {
                // this is a more common way we have seen these fields report in libata
                uint8_t status = M_Byte3(senseFields.fixedCommandSpecificInformation);
                uint8_t error  = M_Byte2(senseFields.fixedCommandSpecificInformation);
                // status cannot have ATA_STATUS_BIT_BUSY, ATA_STATUS_BIT_DEVICE_FAULT, ATA_STATUS_BIT_DATA_REQUEST,
                // ATA_STATUS_BIT_CORRECTED_DATA/ATA_STATUS_BIT_ALIGNMENT_ERROR Status MAY have
                // ATA_STATUS_BIT_SENSE_DATA_AVAILABLE, ATA_STATUS_BIT_SEEK_COMPLETE Error must only set
                // ATA_ERROR_BIT_ABORT
                if ((status & ATA_STATUS_BIT_READY) && (status & ATA_STATUS_BIT_ERROR) &&
                    !(status & ATA_STATUS_BIT_BUSY) && !(status & ATA_STATUS_BIT_DEVICE_FAULT) &&
                    !(status & ATA_STATUS_BIT_DATA_REQUEST) && !(status & ATA_STATUS_BIT_ALIGNMENT_ERROR) &&
                    error == ATA_ERROR_BIT_ABORT)
                {
                    // Looks like ATA status in the CSI field (libATA pattern).
                    // But ONLY set UNALIGNED_WRITE_BUG if the LBA bytes appear to NOT be a simple swap.
                    // If PMCS is putting ATA regs in Information (not CSI), the CSI bytes happen to look
                    // like status/error but the LBA is in the CSI with just reversed byte order.
                    // Skip setting this flag now and let the per-test counters decide at the end.
                    uint8_t expectedLo  = M_Byte0(nopTests[testNum].lbaTestVal);
                    uint8_t expectedMid = M_Byte1(nopTests[testNum].lbaTestVal);
                    uint8_t expectedHi  = M_Byte2(nopTests[testNum].lbaTestVal);
                    bool    isSwappedLBA =
                        (nopResults[testNum].lbaLow == expectedHi && nopResults[testNum].lbaMid == expectedMid &&
                         nopResults[testNum].lbaHi == expectedLo);
                    if (!isSwappedLBA)
                    {
                        // Looks like a common way we've seen this report in libATA which is not the right location, but
                        // we can work around this.
                        set_Hack_ATA_Fixed_Sense_Hack(device, SAT_FIXED_SENSE_HACK_UNALIGNED_WRITE_BUG, PH_BY_PROBE);
                        // Try locating any other part of our command/pattern in the information/command specific
                        // information fields. Note that during debugging 12B and 16B provided different responses with
                        // different registers in different locations! It was observed that with the 12B device and
                        // count were next in command specific wheras with 16B it was LBA registers (not all of them
                        // though)
                        //
                        // Try finding the sent patterns in a different location, or an expected result in a
                        // different location than was expected. This happens in libata with the "unaligned write
                        // command" response.

                        // Search for COUNT pattern in command-specific information field (4 bytes)
                        if (memchr(&senseFields.fixedCommandSpecificInformation, nopTests[testNum].countTestVal,
                                   sizeof(senseFields.fixedCommandSpecificInformation)))
                        {
                            print_tDevice_Verbose_Formatted_String(
                                device, VERBOSITY_COMMAND_VERBOSE,
                                "Test %d: Found COUNT pattern 0x%02X in fixedCommandSpecificInformation\n", testNum,
                                nopTests[testNum].countTestVal);
                        }

                        // Search for COUNT pattern in sense-key-specific information field (3 bytes)
                        if (senseFields.senseKeySpecificInformation.senseKeySpecificValid &&
                            memchr(&senseFields.senseKeySpecificInformation.unknownDataType[0],
                                   nopTests[testNum].countTestVal,
                                   sizeof(senseFields.senseKeySpecificInformation.unknownDataType)))
                        {
                            print_tDevice_Verbose_Formatted_String(
                                device, VERBOSITY_COMMAND_VERBOSE,
                                "Test %d: Found COUNT pattern 0x%02X in senseKeySpecificInformation\n", testNum,
                                nopTests[testNum].countTestVal);
                        }

                        // Search for LBA pattern (must check as single 32-bit value or byte-by-byte)
                        uint32_t lbaLowByte = M_Byte0(nopTests[testNum].lbaTestVal);
                        uint32_t lbaMidByte = M_Byte1(nopTests[testNum].lbaTestVal);
                        uint32_t lbaHiByte  = M_Byte2(nopTests[testNum].lbaTestVal);

                        if (memchr(&senseFields.fixedCommandSpecificInformation, M_STATIC_CAST(int, lbaLowByte),
                                   sizeof(senseFields.fixedCommandSpecificInformation)))
                        {
                            print_tDevice_Verbose_Formatted_String(
                                device, VERBOSITY_COMMAND_VERBOSE,
                                "Test %d: Found LBA.Low pattern 0x%02X in fixedCommandSpecificInformation\n", testNum,
                                lbaLowByte);
                        }

                        if (memchr(&senseFields.fixedCommandSpecificInformation, M_STATIC_CAST(int, lbaMidByte),
                                   sizeof(senseFields.fixedCommandSpecificInformation)))
                        {
                            print_tDevice_Verbose_Formatted_String(
                                device, VERBOSITY_COMMAND_VERBOSE,
                                "Test %d: Found LBA.Mid pattern 0x%02X in fixedCommandSpecificInformation\n", testNum,
                                lbaMidByte);
                        }

                        if (memchr(&senseFields.fixedCommandSpecificInformation, M_STATIC_CAST(int, lbaHiByte),
                                   sizeof(senseFields.fixedCommandSpecificInformation)))
                        {
                            print_tDevice_Verbose_Formatted_String(
                                device, VERBOSITY_COMMAND_VERBOSE,
                                "Test %d: Found LBA.Hi pattern 0x%02X in fixedCommandSpecificInformation\n", testNum,
                                lbaHiByte);
                        }

                        if (senseFields.senseKeySpecificInformation.senseKeySpecificValid &&
                            memchr(&senseFields.senseKeySpecificInformation.unknownDataType[0],
                                   M_STATIC_CAST(int, lbaLowByte),
                                   sizeof(senseFields.senseKeySpecificInformation.unknownDataType)))
                        {
                            print_tDevice_Verbose_Formatted_String(
                                device, VERBOSITY_COMMAND_VERBOSE,
                                "Test %d: Found LBA.Low pattern 0x%02X in senseKeySpecificInformation\n", testNum,
                                lbaLowByte);
                        }

                        if (senseFields.senseKeySpecificInformation.senseKeySpecificValid &&
                            memchr(&senseFields.senseKeySpecificInformation.unknownDataType[0],
                                   M_STATIC_CAST(int, lbaMidByte),
                                   sizeof(senseFields.senseKeySpecificInformation.unknownDataType)))
                        {
                            print_tDevice_Verbose_Formatted_String(
                                device, VERBOSITY_COMMAND_VERBOSE,
                                "Test %d: Found LBA.Mid pattern 0x%02X in senseKeySpecificInformation\n", testNum,
                                lbaMidByte);
                        }

                        if (senseFields.senseKeySpecificInformation.senseKeySpecificValid &&
                            memchr(&senseFields.senseKeySpecificInformation.unknownDataType[0],
                                   M_STATIC_CAST(int, lbaHiByte),
                                   sizeof(senseFields.senseKeySpecificInformation.unknownDataType)))
                        {
                            print_tDevice_Verbose_Formatted_String(
                                device, VERBOSITY_COMMAND_VERBOSE,
                                "Test %d: Found LBA.Hi pattern 0x%02X in senseKeySpecificInformation\n", testNum,
                                lbaHiByte);
                        }
                    } // end if (!isSwappedLBA)
                    else
                    {
                        print_tDevice_Verbose_Formatted_String(
                            device, VERBOSITY_COMMAND_VERBOSE,
                            "Test %d: LBA is byte-swapped (not libATA pattern), skipping UNALIGNED_WRITE_BUG flag\n",
                            testNum);
                    }
                }
            }
            else
            {
                // In descriptor format, then this would mean that the descriptor did not come back which
                // basically means we are screwed.
            }
        }
    }

    // Determine test result based on confidence score and consistency
    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                           "NOP Test Loop Complete: successfulMatches=%d, brokenCount=%d, "
                                           "brokenLBA=%d, swappedLBA=%d, confidenceScore=%d\n",
                                           successfulMatches, brokenCountResponses, brokenLBAResponses,
                                           swappedLBAResponses, confidenceScore);
    print_tDevice_Verbose_Formatted_String(
        device, VERBOSITY_COMMAND_VERBOSE,
        "NOP Test Summary: Score=%d, Matches=%d, BrokenCount=%d, BrokenLBA=%d, SwappedLBA=%d\n", confidenceScore,
        successfulMatches, brokenCountResponses, brokenLBAResponses, swappedLBAResponses);
    flush_tDevice_Verbose_Stream(device);

    if (successfulMatches == NOP_MAX_TESTS && confidenceScore >= 50)
    {
        // All tests passed with high confidence
        set_Hack_ATA_Non_Data_Count_Broken(device, false, PH_BY_PROBE);
        set_Hack_ATA_Non_Data_LBA_Broken(device, false, PH_BY_PROBE);
        set_Hack_ATA_Fixed_Sense_Hack(device, SAT_FIXED_SENSE_HACK_ANY_SENSE_ALLOWED, PH_BY_PROBE);
        device->drive_info.passThroughHacks.ataPTHacks.nonDataTest = ATA_NON_DATA_TEST_ALLOW_ALL;
        print_tDevice_Verbose_String(
            device, VERBOSITY_COMMAND_VERBOSE,
            "NOP Test Result: PASS (High Confidence) - Device properly echoes register values in standard locations\n");
    }
    else if (brokenCountResponses == NOP_MAX_TESTS && confidenceScore >= 20)
    {
        // All 6 tests show COUNT broken consistently with moderate-to-high confidence (Broadcom bug pattern)
        set_Hack_ATA_Non_Data_Count_Broken(device, true, PH_BY_PROBE);
        device->drive_info.passThroughHacks.ataPTHacks.nonDataTest = ATA_NON_DATA_TEST_COUNT_ZERO_ONLY;
        print_tDevice_Verbose_String(
            device, VERBOSITY_COMMAND_VERBOSE,
            "NOP Test Result: FAILED - COUNT register consistently zeroed by HBA (Broadcom 9300 pattern detected)\n");
    }
    else if (swappedLBAResponses == NOP_MAX_TESTS && confidenceScore >= 20)
    {
        // All 6 tests show LBA Lo and Hi consistently byte-swapped - SATL returns bytes in reversed byte order
        // The registers are all there, just Lo and Hi are exchanged. Do NOT block commands, just fix extraction.
        set_Hack_ATA_Non_Data_LBA_Broken(device, false, PH_BY_PROBE);
        set_Hack_ATA_Fixed_Sense_Hack(device, SAT_FIXED_SENSE_HACK_FIXED_FORMAT_SWAPPED_LBA_BYTE_ORDER, PH_BY_PROBE);
        device->drive_info.passThroughHacks.ataPTHacks.nonDataTest = ATA_NON_DATA_TEST_ALLOW_ALL;
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                     "NOP Test Result: SWAPPED LBA BYTE ORDER - Lo and Hi bytes consistently reversed, "
                                     "setting SWAPPED_LBA_BYTE_ORDER hack\n");
    }
    else if (brokenLBAResponses == NOP_MAX_TESTS && confidenceScore >= 20)
    {
        // All 6 tests show LBA broken consistently with moderate-to-high confidence
        set_Hack_ATA_Non_Data_LBA_Broken(device, true, PH_BY_PROBE);
        device->drive_info.passThroughHacks.ataPTHacks.nonDataTest = ATA_NON_DATA_TEST_LBA_ZERO_ONLY;
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                     "NOP Test Result: FAILED - LBA register consistently zeroed by HBA\n");
    }
    else if (useAlternateOffsets && countOffsetInResult >= 0 && brokenLBAResponses == NOP_MAX_TESTS &&
             (confidenceScore >= 0 || unalignedWriteResponses == NOP_MAX_TESTS))
    {
        // We successfully discovered a stable COUNT offset while all LBA probes failed in the same way.
        // This means the SATL is returning a reproducible but non-standard fixed-format sense layout.
        // For the libata 21/04 bug, we deliberately allow the workaround even when the NOP command did not
        // return ABORTED, because the repeated 21/04 signature is the stronger indicator that this is the
        // same translator defect. The SAT layer will still only recover fields it can validate later.
        set_Hack_ATA_Non_Data_Count_Broken(device, false, PH_BY_PROBE); // COUNT is recoverable from offset
        set_Hack_ATA_Non_Data_LBA_Broken(device, true, PH_BY_PROBE);    // LBA is misaligned/broken
        set_Hack_ATA_Fixed_Sense_Hack(device, SAT_FIXED_SENSE_HACK_UNALIGNED_WRITE_BUG, PH_BY_PROBE);
        device->drive_info.passThroughHacks.ataPTHacks.nonDataTest = ATA_NON_DATA_TEST_ALLOW_ALL;
        print_tDevice_Verbose_Formatted_String(
            device, VERBOSITY_COMMAND_VERBOSE,
            "NOP Test Decision: TAKING libATA PATH (useAlternateOffsets=true, countOffsetInResult=%d, brokenLBA=%d)\n",
            countOffsetInResult, brokenLBAResponses);
        print_tDevice_Verbose_Formatted_String(
            device, VERBOSITY_COMMAND_VERBOSE,
            "NOP Test Result: WORKAROUND DETECTED - COUNT recoverable at offset %d, LBA misaligned\n",
            countOffsetInResult);
        print_tDevice_Verbose_String(
            device, VERBOSITY_COMMAND_VERBOSE,
            "NOP Test: Setting nonDataLBABroken=true, fixedSenseHack=UNALIGNED_WRITE_BUG, nonDataTest=ALLOW_ALL\n");
        flush_tDevice_Verbose_Stream(device);
    }
    else if (successfulMatches == NOP_MAX_TESTS && brokenCountResponses == NOP_MAX_TESTS &&
             brokenLBAResponses == NOP_MAX_TESTS && !useAlternateOffsets && confidenceScore >= 0)
    {
        // This case was the old behavioral PMCS detection - now handled cleanly by swappedLBAResponses above.
        // Kept as fallback: all 6 tests had consistent behavior, LBA was consistently wrong in some other way,
        // but the command did return the expected ABORTED status (confidenceScore >= 0).
        // A very negative confidence score (e.g. device rejected the command with ASC=20h) drops to INCONCLUSIVE.
        set_Hack_ATA_Non_Data_Count_Broken(device, false, PH_BY_PROBE);
        set_Hack_ATA_Non_Data_LBA_Broken(device, true, PH_BY_PROBE);
        device->drive_info.passThroughHacks.ataPTHacks.nonDataTest = ATA_NON_DATA_TEST_LBA_ZERO_ONLY;
        print_tDevice_Verbose_Formatted_String(
            device, VERBOSITY_COMMAND_VERBOSE,
            "NOP Test Decision: FALLBACK - Success=%d, BrokenCount=%d, BrokenLBA=%d, no alt offsets\n",
            successfulMatches, brokenCountResponses, brokenLBAResponses);
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                     "NOP Test Result: FAILED - LBA consistently wrong but not simple byte swap\n");
    }
    else
    {
        // Low confidence, inconclusive, or mixed results - treat as untested for safety
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "NOP Test Result: INCONCLUSIVE - Success=%d, BrokenCount=%d, "
                                               "BrokenLBA=%d, Score=%d, AltOffsets=%s, Offset=%d\n",
                                               successfulMatches, brokenCountResponses, brokenLBAResponses,
                                               confidenceScore, useAlternateOffsets ? "true" : "false",
                                               countOffsetInResult);
        device->drive_info.passThroughHacks.ataPTHacks.nonDataTest = ATA_NON_DATA_TEST_INDETERMINATE;
    }

    // VERIFICATION TEST: If workarounds were detected, run one final NOP test to confirm the fix works
    // Use a unique test pattern to avoid kernel/driver caching issues
    if (device->drive_info.passThroughHacks.ataPTHacks.fixedSenseHack == SAT_FIXED_SENSE_HACK_UNALIGNED_WRITE_BUG)
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                     "NOP Verification: Running final verification test with workarounds active...\n");

        // Unique verification pattern (not used in the 6 main tests)
        const uint8_t  verificationCountPattern = 0xB8;
        const uint32_t verificationLBAPattern   = 0xECF1D2;

        // Track what was broken before verification
        uint8_t countWasBrokenBefore = (brokenCountResponses == NOP_MAX_TESTS);
        uint8_t lbaWasBrokenBefore   = (brokenLBAResponses == NOP_MAX_TESTS);

        ataReturnTFRs verificationResult;
        explicit_zeroes(&verificationResult, sizeof(ataReturnTFRs));

        eReturnValues verifyRet = ata_NOP(device, ATA_NOP_RETURN_ABORTED, verificationCountPattern,
                                          verificationLBAPattern, &verificationResult);
        if (verifyRet == SUCCESS || verifyRet == ABORTED)
        {
            sNOP_Test_Codes verifyResult = {0, 0};
            eReturnValues   getResult    = get_NOP_Result(&verificationResult, &verifyResult);
            if (getResult == SUCCESS)
            {
                uint8_t countFixedByWorkaround = (verifyResult.countTestVal == verificationCountPattern);
                uint8_t lbaFixedByWorkaround   = (verifyResult.lbaTestVal == verificationLBAPattern);

                print_tDevice_Verbose_Formatted_String(
                    device, VERBOSITY_COMMAND_VERBOSE, "NOP Verification Results: COUNT %s, LBA %s\n",
                    countFixedByWorkaround ? "FIXED" : "STILL_BROKEN", lbaFixedByWorkaround ? "FIXED" : "STILL_BROKEN");

                int verificationBoost = 0;
                if (countFixedByWorkaround && lbaFixedByWorkaround)
                {
                    // Both registers fixed - strong validation of workaround
                    verificationBoost = 35;
                    print_tDevice_Verbose_String(
                        device, VERBOSITY_COMMAND_VERBOSE,
                        "NOP Verification: Both COUNT and LBA fixed by workaround (+35 confidence)\n");
                }
                else if (countFixedByWorkaround && countWasBrokenBefore)
                {
                    // COUNT was broken, now fixed
                    verificationBoost = 15;
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                 "NOP Verification: COUNT fixed by workaround (+15 confidence)\n");
                }
                else if (lbaFixedByWorkaround && lbaWasBrokenBefore)
                {
                    // LBA was broken, now fixed
                    verificationBoost = 15;
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                 "NOP Verification: LBA fixed by workaround (+15 confidence)\n");
                }
                else if ((countFixedByWorkaround && lbaFixedByWorkaround) ||
                         verifyResult.countTestVal == verificationCountPattern)
                {
                    // Partial improvement on something that was broken
                    verificationBoost = 15;
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                 "NOP Verification: Partial improvement detected (+15 confidence)\n");
                }
                else
                {
                    // Workaround didn't help
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                 "NOP Verification: Workaround did not resolve the issue (no boost)\n");
                }

                confidenceScore += verificationBoost;

                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                       "NOP Test Final Score after verification: %d\n",
                                                       confidenceScore);

                // If verification boosted us enough, upgrade INDETERMINATE to a specific determination
                if (confidenceScore >= 50 &&
                    device->drive_info.passThroughHacks.ataPTHacks.nonDataTest == ATA_NON_DATA_TEST_INDETERMINATE)
                {
                    if (countWasBrokenBefore && countFixedByWorkaround)
                    {
                        set_Hack_ATA_Non_Data_Count_Broken(device, true, PH_BY_PROBE);
                        device->drive_info.passThroughHacks.ataPTHacks.nonDataTest = ATA_NON_DATA_TEST_COUNT_ZERO_ONLY;
                        print_tDevice_Verbose_String(
                            device, VERBOSITY_COMMAND_VERBOSE,
                            "NOP Verification Upgrade: Determined COUNT is broken (verified by workaround fix)\n");
                    }
                    else if (lbaWasBrokenBefore && lbaFixedByWorkaround)
                    {
                        set_Hack_ATA_Non_Data_LBA_Broken(device, true, PH_BY_PROBE);
                        device->drive_info.passThroughHacks.ataPTHacks.nonDataTest = ATA_NON_DATA_TEST_LBA_ZERO_ONLY;
                        print_tDevice_Verbose_String(
                            device, VERBOSITY_COMMAND_VERBOSE,
                            "NOP Verification Upgrade: Determined LBA is broken (verified by workaround fix)\n");
                    }
                }
            }
        }
    }
}

OPENSEA_TRANSPORT_API eReturnValues fill_In_ATA_Drive_Info(tDevice* M_NONNULL device)
{
    eReturnValues ret = UNKNOWN;
    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "-->%s-->\n", __func__);
    // Both pointers pointing to the same data.
    uint8_t*  identifyData = M_REINTERPRET_CAST(uint8_t*, &device->drive_info.IdentifyData.ata.Word000);
    uint16_t* ident_word   = &device->drive_info.IdentifyData.ata.Word000;

    ret = initial_Identify_Device(device);
    if (ret == SUCCESS)
    {
        bool     lbaModeSupported = false;
        uint16_t cylinder         = UINT16_C(0);
        uint8_t  head             = UINT8_C(0);
        uint8_t  spt              = UINT8_C(0);

        uint64_t* fillWWN                = M_NULLPTR;
        uint32_t* fillLogicalSectorSize  = M_NULLPTR;
        uint32_t* fillPhysicalSectorSize = M_NULLPTR;
        uint16_t* fillSectorAlignment    = M_NULLPTR;
        uint64_t* fillMaxLba             = M_NULLPTR;

        if (get_Device_InterfaceType(device) == IDE_INTERFACE &&
            device->drive_info.scsiVersion == SCSI_VERSION_NO_STANDARD)
        {
            device->drive_info.scsiVersion =
                SCSI_VERSION_SPC_5; // SPC5. This is what software translator will set at the moment. Can make this
                                    // configurable later, but this should be OK
        }
        ret = SUCCESS;
        if (device->drive_info.lastCommandRTFRs.device &
            DEVICE_SELECT_BIT) // Checking for the device select bit being set to know it's device 1 (Not that we really
                               // need it). This may not always be reported correctly depending on the lower layers of
                               // the OS and hardware. - TJE
        {
            device->drive_info.ata_Options.isDevice1 = true;
        }

        if (le16_to_host(ident_word[0]) & BIT15)
        {
            set_Device_DriveType(device, ATAPI_DRIVE);
            set_Device_MediaType(device, MEDIA_OPTICAL);
        }
        else
        {
            set_Device_DriveType(device, ATA_DRIVE);
        }

        if (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[1])) &&
            is_ATA_Identify_Word_Valid(le16_to_host(ident_word[3])) &&
            is_ATA_Identify_Word_Valid(le16_to_host(ident_word[6])))
        {
            cylinder = le16_to_host(ident_word[1]);      // word 1
            head = M_Byte0(le16_to_host(ident_word[3])); // Word3 - adapted from ESDI so discard high byte. High byte
                                                         // was number of removable drive heads
            spt = M_Byte0(le16_to_host(ident_word[6]));  // Word6
            // According to ATA, word 53, bit 0 set to 1 means the words 54,-58 are valid.
            // if set to zero they MAY be valid....so just check validity on everything
        }

        // set some pointers to where we want to fill in information...we're doing this so that on USB, we can store
        // some info about the child drive, without disrupting the standard drive_info that has already been filled in
        // by the fill_SCSI_Info function
        fillWWN                = &device->drive_info.worldWideName;
        fillLogicalSectorSize  = &device->drive_info.deviceBlockSize;
        fillPhysicalSectorSize = &device->drive_info.devicePhyBlockSize;
        fillSectorAlignment    = &device->drive_info.sectorAlignment;
        fillMaxLba             = &device->drive_info.deviceMaxLba;

        // IDE interface means we're connected to a native SATA/PATA interface so we leave the default pointer alone and
        // don't touch the drive info that was filled in by the SCSI commands since that is how the OS talks to it for
        // read/write and we don't want to disrupt that Everything else is some sort of SAT interface (UDS, SAS,
        // IEEE1394, etc) so we want to fill in bridge info here
        if ((get_Device_InterfaceType(device) != IDE_INTERFACE) && (get_Device_InterfaceType(device) != RAID_INTERFACE))
        {
            device->drive_info.bridge_info.isValid = true;
            fillWWN                                = &device->drive_info.bridge_info.childWWN;
            fillLogicalSectorSize                  = &device->drive_info.bridge_info.childDeviceBlockSize;
            fillPhysicalSectorSize                 = &device->drive_info.bridge_info.childDevicePhyBlockSize;
            fillSectorAlignment                    = &device->drive_info.bridge_info.childSectorAlignment;
            fillMaxLba                             = &device->drive_info.bridge_info.childDeviceMaxLba;
        }
        // this will catch all IDE interface devices to set a vendor identification IF one is not already set
        else if (safe_strlen(device->drive_info.T10_vendor_ident) == 0)
        {
            // vendor ID is not set, so set it to ATA like SAT spec
            device->drive_info.T10_vendor_ident[0] = 'A';
            device->drive_info.T10_vendor_ident[1] = 'T';
            device->drive_info.T10_vendor_ident[2] = 'A';
            device->drive_info.T10_vendor_ident[3] = 0;
            device->drive_info.T10_vendor_ident[4] = 0;
            device->drive_info.T10_vendor_ident[5] = 0;
            device->drive_info.T10_vendor_ident[6] = 0;
            device->drive_info.T10_vendor_ident[7] = 0;
        }
        device->drive_info.numberOfLUs = 1;

        if ((get_Device_InterfaceType(device) != IDE_INTERFACE) && (get_Device_InterfaceType(device) != RAID_INTERFACE))
        {
            fill_ATA_Strings_From_Identify_Data(identifyData, device->drive_info.bridge_info.childDriveMN,
                                                device->drive_info.bridge_info.childDriveSN,
                                                device->drive_info.bridge_info.childDriveFW);
            if (is_Seagate_Family(device))
            {
                char*  p1    = device->drive_info.bridge_info.childDriveSN;
                char** snptr = &p1;
                seagate_External_SN_Cleanup(snptr, SERIAL_NUM_LEN + 1);
            }
        }
        else
        {
            fill_ATA_Strings_From_Identify_Data(identifyData, device->drive_info.product_identification,
                                                device->drive_info.serialNumber, device->drive_info.product_revision);
        }

        if (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[47])) && M_Byte0(le16_to_host(ident_word[47])) > 0)
        {
            device->drive_info.ata_Options.readWriteMultipleSupported = true;
        }
        // assume PATA until we get other data to tell us otherwise.
        device->drive_info.ata_Options.isParallelTransport = true;
        device->drive_info.ata_Options.noNeedLegacyDeviceHeadCompatBits =
            false; // for PATA devices, continue setting these bits for backwards compatibility.
        *fillLogicalSectorSize  = LEGACY_DRIVE_SEC_SIZE; // start with this and change later
        *fillPhysicalSectorSize = LEGACY_DRIVE_SEC_SIZE; // start with this and change later
        // clear DMA support until it is found later
        set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_NO_DMA);
        if (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[49])))
        {
            if (le16_to_host(ident_word[49]) & BIT9)
            {
                lbaModeSupported = true;
            }
            if (le16_to_host(ident_word[49]) & BIT8)
            {
                device->drive_info.ata_Options.dmaSupported = true;
                // do not set DMA mode here. Let other field checks set this.
            }
        }

        bool words64to70Valid = false;
        bool word88Valid      = false;
        if (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[53])))
        {
            if (le16_to_host(ident_word[53]) & BIT2)
            {
                word88Valid = true;
            }
            if (le16_to_host(ident_word[53]) & BIT1)
            {
                words64to70Valid = true;
            }
            if ((le16_to_host(ident_word[53]) & BIT0) || (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[54])) &&
                                                          is_ATA_Identify_Word_Valid(le16_to_host(ident_word[55])) &&
                                                          is_ATA_Identify_Word_Valid(le16_to_host(ident_word[56])) &&
                                                          is_ATA_Identify_Word_Valid(le16_to_host(ident_word[57])) &&
                                                          is_ATA_Identify_Word_Valid(le16_to_host(ident_word[58]))))
            {
                // only override if these are non-zero. If all are zero, then we cannot determine the current
                // configuration and should rely on the defaults read earlier. This is being checked again since a
                // device may set bit0 of word 53 meaning this is a valid field. however if the values are zero, we do
                // not want to use them.
                if (le16_to_host(ident_word[54]) > 0 && M_Byte0(le16_to_host(ident_word[55])) > 0 &&
                    M_Byte0(le16_to_host(ident_word[56])) > 0)
                {
                    cylinder = le16_to_host(ident_word[54]);          // word 54
                    head     = M_Byte0(le16_to_host(ident_word[55])); // Word55
                    spt      = M_Byte0(le16_to_host(ident_word[56])); // Word56
                }
            }
        }

        bool sanitizeSupported = false;
        if (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[59])))
        {
            // set the number of logical sectors per DRQ data block (current setting)
            device->drive_info.ata_Options.logicalSectorsPerDRQDataBlock = M_Byte0(le16_to_host(ident_word[59]));
            sanitizeSupported = M_ToBool(le16_to_host(ident_word[59]) & BIT12);
        }
        else
        {
            // if we do not know the current read/write multiple setting, do not use these commands on these really old
            // drives!
            device->drive_info.ata_Options.readWriteMultipleSupported = false;
        }

        // simulate a max LBA into device information
        *fillMaxLba = C_CAST(uint64_t, cylinder) * C_CAST(uint64_t, head) * C_CAST(uint64_t, spt);

        if (lbaModeSupported || (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[60])) ||
                                 is_ATA_Identify_Word_Valid(le16_to_host(ident_word[61]))))
        {
            lbaModeSupported = true; // workaround for some USB devices that do support lbamode as can be seen by
                                     // reading this LBA value
            *fillMaxLba = words_To_Uint32(le16_to_host(ident_word[61]), le16_to_host(ident_word[60]));
        }
        else
        {
            device->drive_info.ata_Options.chsModeOnly = true;
        }

        // Word62 has SWDMA, but this is long obsolete. Just use PIO mode instead-TJE
        if (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[62])))
        {
            // SWDMA
            // uint8_t swdmaSupported = get_8bit_range_uint16(le16_to_host(ident_word[62]), 2, 0);
            uint8_t swdmaSelected = get_8bit_range_uint16(le16_to_host(ident_word[62]), 10, 8);
            if (swdmaSelected)
            {
                set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_NO_DMA);
                device->drive_info.ata_Options.dmaSupported = false;
            }
        }

        if (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[63])))
        {
            // MWDMA
            // uint8_t mwdmaSupported = get_8bit_range_uint16(le16_to_host(ident_word[63]), 2, 0);
            uint8_t mwdmaSelected = get_8bit_range_uint16(le16_to_host(ident_word[63]), 10, 8);
            if (mwdmaSelected)
            {
                set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_MWDMA); // assume this until we find MWDMA or UDMA modes
            }
        }

        bool extendedLBAFieldValid = false;
        if (words64to70Valid && is_ATA_Identify_Word_Valid(le16_to_host(ident_word[69])))
        {
            // DCO DMA
            if (le16_to_host(ident_word[69]) & BIT12)
            {
                device->drive_info.ata_Options.dcoDMASupported = true;
            }
            // set read/write buffer DMA
            if (le16_to_host(ident_word[69]) & BIT11)
            {
                device->drive_info.ata_Options.readBufferDMASupported = true;
            }
            if (le16_to_host(ident_word[69]) & BIT10)
            {
                device->drive_info.ata_Options.writeBufferDMASupported = true;
            }
            // HPA security ext DMA
            if (le16_to_host(ident_word[69]) & BIT9)
            {
                device->drive_info.ata_Options.hpaSecurityExtDMASupported = true;
            }
            if (le16_to_host(ident_word[69]) & BIT8)
            {
                device->drive_info.ata_Options.downloadMicrocodeDMASupported = true;
            }
            if (le16_to_host(ident_word[69]) & BIT3)
            {
                extendedLBAFieldValid = true;
            }
            if (device->drive_info.zonedType != ZONED_TYPE_HOST_MANAGED)
            {
                // zoned capabilities (ACS4)
                device->drive_info.zonedType = C_CAST(uint8_t, le16_to_host(ident_word[69]) & (BIT0 | BIT1));
            }
        }

        // SATA Capabilities (Words 76 & 77)
        if (is_ATA_Identify_Word_Valid_SATA(le16_to_host(ident_word[76])))
        {
            device->drive_info.ata_Options.isParallelTransport              = false;
            device->drive_info.ata_Options.noNeedLegacyDeviceHeadCompatBits = true;
            // check for native command queuing support
            if (le16_to_host(ident_word[76]) & BIT8)
            {
                device->drive_info.ata_Options.nativeCommandQueuingSupported = true;
            }
            if (le16_to_host(device->drive_info.IdentifyData.ata.Word076) & BIT15)
            {
                device->drive_info.ata_Options.sataReadLogDMASameAsPIO = true;
            }
        }

        bool smartSupported = false;
        if (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[82])))
        {
            smartSupported                              = M_ToBool(le16_to_host(ident_word[82]) & BIT0);
            device->drive_info.ata_Options.nopSupported = M_ToBool(le16_to_host(ident_word[82]) & BIT14);
        }

        if (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[85])))
        {
            device->drive_info.ata_Options.nopSupported =
                M_ToBool(le16_to_host(ident_word[85]) & BIT14) || device->drive_info.ata_Options.nopSupported;
        }

        bool words119to120Valid = false;
        if (is_ATA_Identify_Word_Valid_With_Bits_14_And_15(le16_to_host(ident_word[83])) &&
            is_ATA_Identify_Word_Valid(le16_to_host(ident_word[86])))
        {
            if (le16_to_host(ident_word[86]) & BIT15)
            {
                words119to120Valid = true;
            }
            // check that 48bit is supported
            if (le16_to_host(ident_word[83]) & BIT10)
            {
                device->drive_info.ata_Options.fourtyEightBitAddressFeatureSetSupported = true;
            }
            // check for tagged command queuing support
            if (le16_to_host(ident_word[83]) & BIT1 || le16_to_host(ident_word[86]) & BIT1)
            {
                device->drive_info.ata_Options.taggedCommandQueuingSupported = true;
            }
        }

        bool word84Valid = false;
        bool word87Valid = false;
        if (is_ATA_Identify_Word_Valid_With_Bits_14_And_15(le16_to_host(ident_word[84])))
        {
            word84Valid = true;
        }
        if (is_ATA_Identify_Word_Valid_With_Bits_14_And_15(le16_to_host(ident_word[87])))
        {
            word87Valid = true;
        }

        // GPL support
        if ((word84Valid && le16_to_host(ident_word[84]) & BIT5) ||
            (word87Valid && le16_to_host(ident_word[87]) & BIT5))
        {
            device->drive_info.ata_Options.generalPurposeLoggingSupported = true;
        }

        if ((word84Valid && le16_to_host(ident_word[84]) & BIT8) ||
            (word87Valid && le16_to_host(ident_word[87]) & BIT8))
        {
            // get the WWN - one of the only big endian fields in ATA
            *fillWWN = words_To_Uint64(le16_to_host(ident_word[108]), le16_to_host(ident_word[109]),
                                           le16_to_host(ident_word[110]), le16_to_host(ident_word[111]));
        }
        else
        {
            *fillWWN = 0;
        }

        // check for UDMA support
        if (word88Valid && is_ATA_Identify_Word_Valid(le16_to_host(ident_word[88])) &&
            le16_to_host(ident_word[88]) & 0x007F)
        {
            set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_UDMA);
        }

        // another check to make sure we've identified device 1 correctly
        if (is_ATA_Identify_Word_Valid_With_Bits_14_And_15(le16_to_host(ident_word[93])))
        {
            if (get_8bit_range_uint16(le16_to_host(ident_word[93]), 12, 8) > 0 && le16_to_host(ident_word[93]) & BIT8)
            {
                device->drive_info.ata_Options.isDevice1 = true;
            }
        }

        if (lbaModeSupported && *fillMaxLba >= MAX_28BIT)
        {
            // max LBA from other words since 28bit max field is maxed out
            // check words 100-103 are valid values
            if (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[100])) ||
                is_ATA_Identify_Word_Valid(le16_to_host(ident_word[101])) ||
                is_ATA_Identify_Word_Valid(le16_to_host(ident_word[102])) ||
                is_ATA_Identify_Word_Valid(le16_to_host(ident_word[103])))
            {
                *fillMaxLba = words_To_Uint64(le16_to_host(ident_word[103]), le16_to_host(ident_word[102]),
                                                  le16_to_host(ident_word[101]), le16_to_host(ident_word[100]));
            }
        }

        // get the sector sizes from the identify data
        if (is_ATA_Identify_Word_Valid_With_Bits_14_And_15(
                le16_to_host(ident_word[106]))) // making sure this word has valid data
        {
            // word 117 is only valid when word 106 bit 12 is set
            if ((le16_to_host(ident_word[106]) & BIT12) == BIT12)
            {
                *fillLogicalSectorSize =
                    words_To_Uint32(le16_to_host(ident_word[118]), le16_to_host(ident_word[117]));
                *fillLogicalSectorSize *= 2; // convert to words to bytes
            }
            else // means that logical sector size is 512bytes
            {
                *fillLogicalSectorSize = LEGACY_DRIVE_SEC_SIZE;
            }
            if ((le16_to_host(ident_word[106]) & BIT13) == 0)
            {
                *fillPhysicalSectorSize = *fillLogicalSectorSize;
            }
            else // multiple logical sectors per physical sector
            {
                uint8_t sectorSizeExponent = UINT8_C(0);
                // get the number of logical blocks per physical blocks
                sectorSizeExponent      = le16_to_host(ident_word[106]) & 0x000F;
                *fillPhysicalSectorSize = C_CAST(uint32_t, *fillLogicalSectorSize* power_Of_Two(sectorSizeExponent));
            }
        }

        if (words119to120Valid && is_ATA_Identify_Word_Valid_With_Bits_14_And_15(le16_to_host(ident_word[119])) &&
            is_ATA_Identify_Word_Valid_With_Bits_14_And_15(le16_to_host(ident_word[120])))
        {
            if (le16_to_host(ident_word[120]) & BIT6) // word120 holds if this is enabled
            {
                device->drive_info.ata_Options.senseDataReportingEnabled = true;
            }
            // Determine if read/write log ext DMA commands are supported
            if (le16_to_host(ident_word[119]) & BIT3 || le16_to_host(ident_word[120]) & BIT3)
            {
                device->drive_info.ata_Options.readLogWriteLogDMASupported = true;
            }
            if (le16_to_host(ident_word[119]) & BIT2 || le16_to_host(ident_word[120]) & BIT2)
            {
                device->drive_info.ata_Options.writeUncorrectableExtSupported = true;
            }
        }

        // get the sector alignment
        if (is_ATA_Identify_Word_Valid_With_Bits_14_And_15(le16_to_host(ident_word[209])))
        {
            // bits 13:0 are valid for alignment. bit 15 will be 0 and bit 14 will be 1. remove bit 14 with an xor
            *fillSectorAlignment = le16_to_host(ident_word[209]) ^ BIT14;
        }

        if (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[217])) && le16_to_host(ident_word[217]) == 0x0001)
        {
            set_Device_MediaType(device, MEDIA_SSD);
        }

        if (is_ATA_Identify_Word_Valid(le16_to_host(ident_word[222])))
        {
            // check if the device is parallel or serial
            uint8_t transportType =
                C_CAST(uint8_t, (le16_to_host(ident_word[222]) & (BIT15 | BIT14 | BIT13 | BIT12)) >> 12);
            switch (transportType)
            {
            case 0x00: // parallel
                break;
            case 0x01: // serial
            case 0x0E: // PCIe
                device->drive_info.ata_Options.isParallelTransport              = false;
                device->drive_info.ata_Options.noNeedLegacyDeviceHeadCompatBits = true;
                break;
            default:
                break;
            }
        }

        // maxLBA
        // acs4 - word 69 bit3 means extended number of user addressable sectors word supported (words 230 - 233) (Use
        // this to get the max LBA since words 100 - 103 may only contain a value of FFFF_FFFF)
        if (extendedLBAFieldValid)
        {
            *fillMaxLba = words_To_Uint64(le16_to_host(ident_word[233]), le16_to_host(ident_word[232]),
                                              le16_to_host(ident_word[231]), le16_to_host(ident_word[230]));
        }
        if (*fillMaxLba > 0 && !device->drive_info.ata_Options.chsModeOnly)
        {
            *fillMaxLba -= 1;
        }

        // Special case for SSD detection. One of these SSDs didn't set the media_type to SSD
        // but it is an SSD. So this match will catch it when this happens. It should be uncommon to find though -TJE
        if (get_Device_MediaType(device) != MEDIA_SSD && safe_strlen(device->drive_info.bridge_info.childDriveMN) > 0 &&
            ((strstr(device->drive_info.bridge_info.childDriveMN, "Seagate SSD") != M_NULLPTR) ||
             (strstr(device->drive_info.bridge_info.childDriveMN, "Rugged SSD") != M_NULLPTR)) &&
            safe_strlen(device->drive_info.bridge_info.childDriveFW) > 0 &&
            ((strstr(device->drive_info.bridge_info.childDriveFW, "UHFS") != M_NULLPTR) ||
             (strstr(device->drive_info.bridge_info.childDriveFW, "ULFS") != M_NULLPTR)))
        {
            set_Device_MediaType(device, MEDIA_SSD);
        }

        if (get_tDevice_ATA_DMA_Mode(device) == ATA_DMA_MODE_NO_DMA && device->drive_info.ata_Options.dmaSupported &&
            device->drive_info.ata_Options.isParallelTransport)
        {
            if (device->drive_info.ata_Options.isParallelTransport)
            {
                // most likely some old drive with SWDMA only. Disable DMA mode commands just to be sure everything
                // works as expected.-TJE
                device->drive_info.ata_Options.dmaSupported                    = false;
                set_Hack_ATA_DMA_Not_Supported(device, true, PH_BY_PROBE);
            }
            else
            {
                // weird case as all SATA will support DMA...so set the lowest DMA mode...should be compatible as any
                // incompatible translators will retry and turn this off
                set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_DMA);
            }
        }

        if (device->drive_info.passThroughHacks.ataPTHacks.dmaNotSupported)
        {
            // turn off the DMA supported bits so upper layers issue PIO mode commands instead.
            set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_NO_DMA);
            device->drive_info.ata_Options.dmaSupported                  = false;
            device->drive_info.ata_Options.readLogWriteLogDMASupported   = false;
            device->drive_info.ata_Options.readBufferDMASupported        = false;
            device->drive_info.ata_Options.writeBufferDMASupported       = false;
            device->drive_info.ata_Options.downloadMicrocodeDMASupported = false;
            device->drive_info.ata_Options.sataReadLogDMASameAsPIO       = false;
            device->drive_info.ata_Options.dcoDMASupported               = false;
            device->drive_info.ata_Options.hpaSecurityExtDMASupported    = false;
        }

        // This is to detect realtek USB to NVMe device since it will respond to SAT ATA identify commands with valid
        // strings and NOTHING else. If it has a SATA drive, these will all report DMA mode of some kind and a maxLBA
        // and will never be ATAPI So this should be a reasonably good check to catch this thing for now.
        if (device->drive_info.passThroughHacks.ataPTHacks.possilbyEmulatedNVMe &&
            (!device->drive_info.ata_Options.dmaSupported && get_tDevice_ATA_DMA_Mode(device) == ATA_DMA_MODE_NO_DMA &&
             *fillMaxLba == 0 && get_Device_DriveType(device) != ATAPI_DRIVE))
        {
            // This means it's an emulated NVMe device where only the MN/SN/FW were reported.
            set_Device_DriveType(device, SCSI_DRIVE);
        }
        else if ((!device->drive_info.ata_Options.dmaSupported &&
                  get_tDevice_ATA_DMA_Mode(device) == ATA_DMA_MODE_NO_DMA && *fillMaxLba == 0 &&
                  get_Device_DriveType(device) != ATAPI_DRIVE) &&
                 word84Valid == false && word87Valid == false && words119to120Valid == false &&
                 sanitizeSupported == false && smartSupported == false)
        {
            // This very likely is emulated since a valid ATA device will have fillMaxLba set to SOMETHING even in
            // really old CHS drives since the LBA is simulated in software.
            print_tDevice_Verbose_String(device, VERBOSITY_DEFAULT,
                                         "WARNING: possible RTL 9210 detected and missed with all other checks.\n");
            print_tDevice_Verbose_String(device, VERBOSITY_DEFAULT,
                                         "         this may cause adverse behavior and require --forceSCSI\n");
            set_Hack_ATA_Possibly_Emulated_NVMe(device, true, PH_BY_PROBE);
            set_Hack_ATA_Known_Realtek_USB(device, true, PH_BY_PROBE);
        }

        if (get_Device_InterfaceType(device) == SCSI_INTERFACE)
        {
            // for the SCSI interface, copy this information back to the main drive info since SCSI translated info may
            // truncate these fields and we don't want that
            if (0 != safe_memcpy(device->drive_info.product_identification,
                                 sizeof(device->drive_info.product_identification),
                                 device->drive_info.bridge_info.childDriveMN, MODEL_NUM_LEN))
            {
                return MEMORY_FAILURE;
            }
            if (0 != safe_memcpy(device->drive_info.serialNumber, sizeof(device->drive_info.serialNumber),
                                 device->drive_info.bridge_info.childDriveSN, SERIAL_NUM_LEN))
            {
                return MEMORY_FAILURE;
            }
            if (0 != safe_memcpy(device->drive_info.product_revision, sizeof(device->drive_info.product_revision),
                                 device->drive_info.bridge_info.childDriveFW, FW_REV_LEN))
            {
                return MEMORY_FAILURE;
            }
            device->drive_info.worldWideName = device->drive_info.bridge_info.childWWN;
        }
    }
    else
    {
        ret = FAILURE;
    }
    // This may not be required...need to do some testing to see if reading the logs below wakes a drive up - TJE
    if (M_Word0(device->dFlags) == DO_NOT_WAKE_DRIVE || M_Word0(device->dFlags) == FAST_SCAN)
    {
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "Quiting device discovery early for %s per DO_NOT_WAKE_DRIVE\n",
                                               device->drive_info.serialNumber);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Drive type: %d\n",
                                               get_Device_DriveType(device));
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Interface type: %d\n",
                                               get_Device_InterfaceType(device));
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Media type: %d\n",
                                               get_Device_MediaType(device));
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "SN: %s\n",
                                               device->drive_info.serialNumber);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "<--%s\n", __func__);
        return ret;
    }

    switch (device->drive_info.passThroughHacks.ataPTHacks.dmaModeSelection)
    {
    case ATA_DMA_SEL_NO_DMA:
        // PIO-only: force NO_DMA and clear the DMA support bits so the upper layers issue PIO.
        // Defense-in-depth: honored directly from the selection so a profile that only sets the
        // enum (not the separate dmaNotSupported hack) still lands in PIO regardless of the
        // evaluation order of the two fields.
        set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_NO_DMA);
        device->drive_info.ata_Options.dmaSupported                  = false;
        device->drive_info.ata_Options.readLogWriteLogDMASupported   = false;
        device->drive_info.ata_Options.readBufferDMASupported        = false;
        device->drive_info.ata_Options.writeBufferDMASupported       = false;
        device->drive_info.ata_Options.downloadMicrocodeDMASupported = false;
        device->drive_info.ata_Options.sataReadLogDMASameAsPIO       = false;
        device->drive_info.ata_Options.dcoDMASupported               = false;
        device->drive_info.ata_Options.hpaSecurityExtDMASupported    = false;
        break;
    case ATA_DMA_SEL_USE_DMA:
        // forcing using DMA mode instead of UDMA since the translator doesn't like UDMA mode set
        if (!device->drive_info.passThroughHacks.ataPTHacks.dmaNotSupported)
        {
            set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_DMA);
        }
        break;
    case ATA_DMA_SEL_USE_UDMA:
        // known-good adapter: keep UDMA as the SAT DMA protocol even though the library default below
        // prefers the generic DMA protocol. Only reassert when identify actually negotiated UDMA so we
        // never upgrade a MWDMA-only drive to UDMA.
        if (!device->drive_info.passThroughHacks.ataPTHacks.dmaNotSupported &&
            get_tDevice_ATA_DMA_Mode(device) == ATA_DMA_MODE_UDMA)
        {
            set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_UDMA);
        }
        break;
    case ATA_DMA_SEL_USE_EITHER:
        // either protocol is acceptable - keep the negotiated value determined by the identify path above
        break;
    case ATA_DMA_SEL_AUTO:
    default:
        // SATA default: SAT DMA commands prefer the generic DMA protocol since SATA-over-SCSI
        // translators have been found that misbehave with the UDMA DMA-protocol bits. The drive
        // remains DMA-capable; only the protocol field changes.
        // PATA default: keep UDMA when the drive negotiated it (translators that handle PATA
        // are expected to support UDMA); canonicalize SWDM/MWDM to plain DMA. Adapters verified
        // for UDMA are profile-stamped with ATA_DMA_SEL_USE_UDMA to opt in regardless of the
        // transport.
        if (!device->drive_info.passThroughHacks.ataPTHacks.dmaNotSupported)
        {
            if (device->drive_info.ata_Options.isParallelTransport)
            {
                if (get_tDevice_ATA_DMA_Mode(device) == ATA_DMA_MODE_MWDMA)
                {
                    set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_DMA);
                }
            }
            else if (get_tDevice_ATA_DMA_Mode(device) == ATA_DMA_MODE_UDMA)
            {
                set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_DMA);
            }
        }
        break;
    }

    // Check if we were given any force flags regarding how we talk to ATA drives.
    if ((device->dFlags & FORCE_ATA_PIO_ONLY) != 0)
    {
        // turn off the DMA supported bits so upper layers issue PIO mode commands instead.
        set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_NO_DMA);
        device->drive_info.ata_Options.dmaSupported                  = false;
        device->drive_info.ata_Options.readLogWriteLogDMASupported   = false;
        device->drive_info.ata_Options.readBufferDMASupported        = false;
        device->drive_info.ata_Options.writeBufferDMASupported       = false;
        device->drive_info.ata_Options.downloadMicrocodeDMASupported = false;
        device->drive_info.ata_Options.sataReadLogDMASameAsPIO       = false;
        device->drive_info.ata_Options.dcoDMASupported               = false;
        device->drive_info.ata_Options.hpaSecurityExtDMASupported    = false;
    }
    // check if we're being asked to set the protocol to DMA for DMA commands (default behavior depends on drive support
    // from identify)
    if ((device->dFlags & FORCE_ATA_DMA_SAT_MODE) != 0)
    {
        set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_DMA);
    }
    // check if we're being asked to set the protocol to UDMA for DMA commands (default behavior depends on drive
    // support from identify)
    if ((device->dFlags & FORCE_ATA_UDMA_SAT_MODE) != 0)
    {
        set_tDevice_ATA_DMA_Mode(device, ATA_DMA_MODE_UDMA);
    }

    // device->drive_info.softSATFlags.senseDataDescriptorFormat = true;//by default software SAT will set this to
    // descriptor format so that ATA pass-through works as expected with RTFRs. only bother reading logs if GPL is
    // supported...not going to bother with SMART even though some of the things we are looking for are in SMART - TJE
    if (ret == SUCCESS && device->drive_info.ata_Options.generalPurposeLoggingSupported)
    {
        DECLARE_ZERO_INIT_ARRAY(uint8_t, logBuffer, ATA_LOG_PAGE_LEN_BYTES);
        if (SUCCESS == send_ATA_Read_Log_Ext_Cmd(device, ATA_LOG_DIRECTORY, 0, logBuffer, ATA_LOG_PAGE_LEN_BYTES, 0))
        {
            bool readIDDataLog           = false;
            bool readDeviceStatisticsLog = false;
            // check for support of ID Data Log, Current Device Internal Status, Saved Device Internal Status, Device
            // Statistics Log
            if (get_ATA_Log_Size_From_Directory(logBuffer, ATA_LOG_DEVICE_STATISTICS) > 0)
            {
                readDeviceStatisticsLog = true;
            }
            if (get_ATA_Log_Size_From_Directory(logBuffer, ATA_LOG_CURRENT_DEVICE_INTERNAL_STATUS_DATA_LOG) > 0)
            {
                device->drive_info.softSATFlags.currentInternalStatusLogSupported = true;
            }
            if (get_ATA_Log_Size_From_Directory(logBuffer, ATA_LOG_SAVED_DEVICE_INTERNAL_STATUS_DATA_LOG) > 0)
            {
                device->drive_info.softSATFlags.savedInternalStatusLogSupported = true;
            }
            if (get_ATA_Log_Size_From_Directory(logBuffer, ATA_LOG_IDENTIFY_DEVICE_DATA) > 0)
            {
                readIDDataLog = true;
            }
            // could check any log from address 80h through 9Fh...but one should be enough (used for SAT application
            // client log page translation) Using 90h since that is the first page the application client translation
            // uses.

            if (get_ATA_Log_Size_From_Directory(logBuffer, 0x90) > 0)
            {
                device->drive_info.softSATFlags.hostLogsSupported = true;
            }
            // now read the couple pages of logs we care about to set some more flags for software SAT
            if (readIDDataLog)
            {
                bool copyOfIDData          = false;
                bool supportedCapabilities = false;
                bool zonedDeviceInfo       = false;
                explicit_zeroes(logBuffer, ATA_LOG_PAGE_LEN_BYTES);
                if (SUCCESS == send_ATA_Read_Log_Ext_Cmd(device, ATA_LOG_IDENTIFY_DEVICE_DATA,
                                                         ATA_ID_DATA_LOG_SUPPORTED_PAGES, logBuffer,
                                                         ATA_LOG_PAGE_LEN_BYTES, 0))
                {
                    uint8_t  pageNumber = logBuffer[2];
                    uint16_t revision   = M_BytesTo2ByteValue(logBuffer[1], logBuffer[0]);
                    if (pageNumber == C_CAST(uint8_t, ATA_ID_DATA_LOG_SUPPORTED_PAGES) &&
                        revision >= ATA_ID_DATA_VERSION_1)
                    {
                        // data is valid, so figure out supported pages
                        uint8_t listLen = logBuffer[ATA_ID_DATA_SUP_PG_LIST_LEN_OFFSET];
                        for (uint16_t iter = ATA_ID_DATA_SUP_PG_LIST_OFFSET;
                             iter < C_CAST(uint16_t, listLen + ATA_ID_DATA_SUP_PG_LIST_OFFSET) && iter < UINT16_C(512);
                             ++iter)
                        {
                            switch (logBuffer[iter])
                            {
                            case ATA_ID_DATA_LOG_SUPPORTED_PAGES:
                                break;
                            case ATA_ID_DATA_LOG_COPY_OF_IDENTIFY_DATA:
                                copyOfIDData = true;
                                break;
                            case ATA_ID_DATA_LOG_CAPACITY:
                                break;
                            case ATA_ID_DATA_LOG_SUPPORTED_CAPABILITIES:
                                supportedCapabilities = true;
                                break;
                            case ATA_ID_DATA_LOG_CURRENT_SETTINGS:
                            case ATA_ID_DATA_LOG_ATA_STRINGS:
                            case ATA_ID_DATA_LOG_SECURITY:
                            case ATA_ID_DATA_LOG_PARALLEL_ATA:
                            case ATA_ID_DATA_LOG_SERIAL_ATA:
                                break;
                            case ATA_ID_DATA_LOG_ZONED_DEVICE_INFORMATION:
                                zonedDeviceInfo = true;
                                break;
                            default:
                                break;
                            }
                        }
                    }
                }
                explicit_zeroes(logBuffer, ATA_LOG_PAGE_LEN_BYTES);
                if (copyOfIDData && SUCCESS == send_ATA_Read_Log_Ext_Cmd(device, ATA_LOG_IDENTIFY_DEVICE_DATA,
                                                                         ATA_ID_DATA_LOG_COPY_OF_IDENTIFY_DATA,
                                                                         logBuffer, ATA_LOG_PAGE_LEN_BYTES, 0))
                {
                    device->drive_info.softSATFlags.identifyDeviceDataLogSupported = true;
                }
                explicit_zeroes(logBuffer, ATA_LOG_PAGE_LEN_BYTES);
                if (supportedCapabilities &&
                    SUCCESS == send_ATA_Read_Log_Ext_Cmd(device, ATA_LOG_IDENTIFY_DEVICE_DATA,
                                                         ATA_ID_DATA_LOG_SUPPORTED_CAPABILITIES, logBuffer,
                                                         ATA_LOG_PAGE_LEN_BYTES, 0))
                {
                    uint64_t qword0 = M_BytesTo8ByteValue(logBuffer[7], logBuffer[6], logBuffer[5], logBuffer[4],
                                                          logBuffer[3], logBuffer[2], logBuffer[1], logBuffer[0]);
                    if (qword0 & ATA_ID_DATA_QWORD_VALID_BIT &&
                        M_Byte2(qword0) == ATA_ID_DATA_LOG_SUPPORTED_CAPABILITIES &&
                        M_Word0(qword0) >= ATA_ID_DATA_VERSION_1)
                    {
                        uint64_t downloadCapabilities;
                        uint64_t supportedZACCapabilities;
                        uint64_t supportedCapabilitiesQWord =
                            M_BytesTo8ByteValue(logBuffer[15], logBuffer[14], logBuffer[13], logBuffer[12],
                                                logBuffer[11], logBuffer[10], logBuffer[9], logBuffer[8]);
                        if (supportedCapabilitiesQWord & ATA_ID_DATA_QWORD_VALID_BIT)
                        {
                            if (supportedCapabilitiesQWord & BIT51)
                            {
                                device->drive_info.ata_Options.sanitizeOverwriteDefinitiveEndingPattern = true;
                            }
                            if (supportedCapabilitiesQWord & BIT50)
                            {
                                device->drive_info.softSATFlags.dataSetManagementXLSupported = true;
                            }
                            if (supportedCapabilitiesQWord & BIT48)
                            {
                                device->drive_info.softSATFlags.zeroExtSupported = true;
                            }
                            if (supportedCapabilitiesQWord & BIT29)
                            {
                                device->drive_info.ata_Options.nopSupported = true;
                            }
                        }
                        downloadCapabilities =
                            M_BytesTo8ByteValue(logBuffer[23], logBuffer[22], logBuffer[21], logBuffer[20],
                                                logBuffer[19], logBuffer[18], logBuffer[17], logBuffer[16]);
                        if (downloadCapabilities & ATA_ID_DATA_QWORD_VALID_BIT && downloadCapabilities & BIT34)
                        {
                            device->drive_info.softSATFlags.deferredDownloadSupported = true;
                        }
                        supportedZACCapabilities =
                            M_BytesTo8ByteValue(logBuffer[119], logBuffer[118], logBuffer[117], logBuffer[116],
                                                logBuffer[115], logBuffer[114], logBuffer[113], logBuffer[112]);
                        if (supportedZACCapabilities & ATA_ID_DATA_QWORD_VALID_BIT) // qword valid
                        {
                            // check if any of the ZAC commands are supported.
                            if (supportedZACCapabilities & BIT0 || supportedZACCapabilities & BIT1 ||
                                supportedZACCapabilities & BIT2 || supportedZACCapabilities & BIT3 ||
                                supportedZACCapabilities & BIT4)
                            {
                                // according to what I can find in the spec, a HOST Managed drive reports a different
                                // signature, but doens't set any identify bytes like a host aware drive. because of
                                // this and not being able to get the real signature, this check is the only way to
                                // determine we are talking to an ATA host managed drive. - TJE
                                if (device->drive_info.zonedType == ZONED_TYPE_NOT_ZONED)
                                {
                                    device->drive_info.zonedType = ZONED_TYPE_HOST_MANAGED;
                                }
                            }
                        }
                    }
                }
                explicit_zeroes(logBuffer, ATA_LOG_PAGE_LEN_BYTES);
                if (zonedDeviceInfo && SUCCESS == send_ATA_Read_Log_Ext_Cmd(device, ATA_LOG_IDENTIFY_DEVICE_DATA,
                                                                            ATA_ID_DATA_LOG_ZONED_DEVICE_INFORMATION,
                                                                            logBuffer, ATA_LOG_PAGE_LEN_BYTES, 0))
                {
                    uint64_t qword0 = M_BytesTo8ByteValue(logBuffer[7], logBuffer[6], logBuffer[5], logBuffer[4],
                                                          logBuffer[3], logBuffer[2], logBuffer[1], logBuffer[0]);
                    if (qword0 & ATA_ID_DATA_QWORD_VALID_BIT &&
                        M_Byte2(qword0) == ATA_ID_DATA_LOG_ZONED_DEVICE_INFORMATION &&
                        M_Word0(qword0) >= ATA_ID_DATA_VERSION_1) // validating we got the right page
                    {
                        // according to what I can find in the spec, a HOST Managed drive reports a different signature,
                        // but doens't set any identify bytes like a host aware drive. because of this and not being
                        // able to get the real signature, this check is the only way to determine we are talking to an
                        // ATA host managed drive. - TJE
                        if (device->drive_info.zonedType == ZONED_TYPE_NOT_ZONED)
                        {
                            device->drive_info.zonedType = ZONED_TYPE_HOST_MANAGED;
                        }
                    }
                }
            }
            if (readDeviceStatisticsLog)
            {
                explicit_zeroes(logBuffer, ATA_LOG_PAGE_LEN_BYTES);
                if (SUCCESS == send_ATA_Read_Log_Ext_Cmd(device, ATA_LOG_DEVICE_STATISTICS, ATA_DEVICE_STATS_LOG_LIST,
                                                         logBuffer, ATA_LOG_PAGE_LEN_BYTES, 0))
                {
                    uint16_t iter            = ATA_DEV_STATS_SUP_PG_LIST_OFFSET;
                    uint8_t  numberOfEntries = logBuffer[ATA_DEV_STATS_SUP_PG_LIST_LEN_OFFSET];
                    for (iter = ATA_DEV_STATS_SUP_PG_LIST_OFFSET;
                         iter < (numberOfEntries + ATA_DEV_STATS_SUP_PG_LIST_OFFSET) && iter < ATA_LOG_PAGE_LEN_BYTES;
                         ++iter)
                    {
                        switch (logBuffer[iter])
                        {
                        case ATA_DEVICE_STATS_LOG_LIST:
                            break;
                        case ATA_DEVICE_STATS_LOG_GENERAL:
                            device->drive_info.softSATFlags.deviceStatsPages.generalStatisitcsSupported = true;
                            break;
                        case ATA_DEVICE_STATS_LOG_FREE_FALL:
                            break;
                        case ATA_DEVICE_STATS_LOG_ROTATING_MEDIA:
                            device->drive_info.softSATFlags.deviceStatsPages.rotatingMediaStatisticsPageSupported =
                                true;
                            break;
                        case ATA_DEVICE_STATS_LOG_GEN_ERR:
                            device->drive_info.softSATFlags.deviceStatsPages.generalErrorStatisticsSupported = true;
                            break;
                        case ATA_DEVICE_STATS_LOG_TEMP:
                            device->drive_info.softSATFlags.deviceStatsPages.temperatureStatisticsSupported = true;
                            break;
                        case ATA_DEVICE_STATS_LOG_TRANSPORT:
                            break;
                        case ATA_DEVICE_STATS_LOG_SSD:
                            device->drive_info.softSATFlags.deviceStatsPages.solidStateDeviceStatisticsSupported = true;
                            break;
                        default:
                            break;
                        }
                    }
                    if (device->drive_info.softSATFlags.deviceStatsPages.generalStatisitcsSupported)
                    {
                        // need to read this page and check if the data and time timestamp statistic is supported
                        explicit_zeroes(logBuffer, ATA_LOG_PAGE_LEN_BYTES);
                        if (SUCCESS == send_ATA_Read_Log_Ext_Cmd(device, ATA_LOG_DEVICE_STATISTICS,
                                                                 ATA_DEVICE_STATS_LOG_GENERAL, logBuffer,
                                                                 ATA_LOG_PAGE_LEN_BYTES, 0))
                        {
                            uint64_t qword0 =
                                M_BytesTo8ByteValue(logBuffer[7], logBuffer[6], logBuffer[5], logBuffer[4],
                                                    logBuffer[3], logBuffer[2], logBuffer[1], logBuffer[0]);
                            if (M_Byte2(qword0) == ATA_DEVICE_STATS_LOG_GENERAL &&
                                M_Word0(qword0) >= ATA_DEV_STATS_VERSION_1) // validating we got the right page
                            {
                                uint64_t dateAndTime =
                                    M_BytesTo8ByteValue(logBuffer[63], logBuffer[62], logBuffer[61], logBuffer[60],
                                                        logBuffer[59], logBuffer[58], logBuffer[57], logBuffer[56]);
                                if (dateAndTime & ATA_DEV_STATS_STATISTIC_SUPPORTED_BIT)
                                {
                                    device->drive_info.softSATFlags.deviceStatsPages.dateAndTimeTimestampSupported =
                                        true;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    // Test for passthrough hacks on non-data commands (e.g., Broadcom count zeroing, libata sense data misalignment)
    // This test runs after identify succeeds to ensure it has meaning and doesn't interfere with basic device
    // detection. If the adapter profile already knows where the RTFRs sit in fixed-format sense data
    // (fixedSenseFormat != FF_FMT_TEST_WITH_NOP), the six-NOP probe sequence is skipped and the same
    // outcomes the test would have determined are applied directly from that prior knowledge.
    if (ret == SUCCESS)
    {
        switch (get_Hack_ATA_Fixed_Sense_Format(device))
        {
        case FF_FMT_SAT3_LATER_FIXED_FORMAT:
            // SAT-3 and later: the fixed-format sense response is SAT compliant, so trust all responses - the
            // same outcome as a high-confidence PASS without spending six NOP commands discovering it.
            set_Hack_ATA_Non_Data_Count_Broken(device, false, PH_BY_ADAPTER_ID);
            set_Hack_ATA_Non_Data_LBA_Broken(device, false, PH_BY_ADAPTER_ID);
            set_Hack_ATA_Fixed_Sense_Hack(device, SAT_FIXED_SENSE_HACK_ANY_SENSE_ALLOWED, PH_BY_ADAPTER_ID);
            device->drive_info.passThroughHacks.ataPTHacks.nonDataTest = ATA_NON_DATA_TEST_ALLOW_ALL;
            device->drive_info.passThroughHacks.ataPTHacks.nonDataTestFromAdapterID = true;
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                         "NOP Test: SKIPPED - adapter profile prior knowledge SAT3+ "
                                         "fixed-format, applying compliant results\n");
            break;
        case FF_FMT_SAT2_FIXED_FORMAT:
            // SAT-2 era (libata/ACS style): the same outcome as the test's libata path - COUNT is recovered
            // from the command-specific-information offset while the LBA is misaligned, so the
            // UNALIGNED_WRITE_BUG workaround is armed and the SAT layer extracts the RTFRs from the
            // alternate location post-execution.
            set_Hack_ATA_Non_Data_Count_Broken(device, false, PH_BY_ADAPTER_ID);
            set_Hack_ATA_Non_Data_LBA_Broken(device, true, PH_BY_ADAPTER_ID);
            set_Hack_ATA_Fixed_Sense_Hack(device, SAT_FIXED_SENSE_HACK_UNALIGNED_WRITE_BUG, PH_BY_ADAPTER_ID);
            device->drive_info.passThroughHacks.ataPTHacks.nonDataTest = ATA_NON_DATA_TEST_ALLOW_ALL;
            device->drive_info.passThroughHacks.ataPTHacks.nonDataTestFromAdapterID = true;
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                         "NOP Test: SKIPPED - adapter profile prior knowledge SAT2/libata "
                                         "fixed-format, applying libata workaround results\n");
            break;
        case FF_FMT_TEST_WITH_NOP:
        default:
            test_Passthrough_Register_Response_NonData(device);
            break;
        }
        flush_tDevice_Verbose_Stream(device);
    }
    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Drive type: %d\n",
                                           get_Device_DriveType(device));
    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Interface type: %d\n",
                                           get_Device_InterfaceType(device));
    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Media type: %d\n",
                                           get_Device_MediaType(device));
    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "SN: %s\n",
                                           device->drive_info.serialNumber);
    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "%s <--\n", __func__);
    flush_tDevice_Verbose_Stream(device);
    return ret;
}

uint16_t ata_Is_Extended_Power_Conditions_Feature_Supported(uint16_t* M_NONNULL pIdentify)
{
    ptAtaIdentifyData pIdent = C_CAST(ptAtaIdentifyData, pIdentify);
    // BIT7 according to ACS 3 rv 5 for EPC
    return (pIdent->Word119 & BIT7);
}

uint16_t ata_Is_One_Extended_Power_Conditions_Feature_Supported(uint16_t* M_NONNULL pIdentify)
{
    ptAtaIdentifyData pIdent = C_CAST(ptAtaIdentifyData, pIdentify);
    return (pIdent->Word120 & BIT7);
}

M_DEPRECATED_REASON("Use print_tDevice_Verbose_ATA_Command_Information instead")
OPENSEA_TRANSPORT_API void print_Verbose_ATA_Command_Information(
    const ataPassthroughCommand* M_NONNULL ataCommandOptions)
{
    print_str("Sending SAT ATA Pass-Through Command:\n");
    // protocol
    print_str("\tProtocol: ");
    switch (ataCommandOptions->commadProtocol)
    {
    case ATA_PROTOCOL_PIO:
        print_str("PIO");
        break;
    case ATA_PROTOCOL_DMA:
        print_str("DMA");
        break;
    case ATA_PROTOCOL_NO_DATA:
        print_str("NON-Data");
        break;
    case ATA_PROTOCOL_DEV_RESET:
        print_str("Device Reset");
        break;
    case ATA_PROTOCOL_DEV_DIAG:
        print_str("Device Diagnostic");
        break;
    case ATA_PROTOCOL_DMA_QUE:
        print_str("DMA Queued");
        break;
    case ATA_PROTOCOL_PACKET:
    case ATA_PROTOCOL_PACKET_DMA:
        print_str("Packet");
        break;
    case ATA_PROTOCOL_DMA_FPDMA:
        print_str("FPDMA");
        break;
    case ATA_PROTOCOL_SOFT_RESET:
        print_str("Soft Reset");
        break;
    case ATA_PROTOCOL_HARD_RESET:
        print_str("Hard Reset");
        break;
    case ATA_PROTOCOL_RET_INFO:
        print_str("Return Response Information");
        break;
    case ATA_PROTOCOL_UDMA:
        print_str("UDMA");
        break;
    default:
        break;
    }
    print_str("\n");
    print_str("\tData Direction: ");
    // Data Direction:
    switch (ataCommandOptions->commandDirection)
    {
    case XFER_NO_DATA:
        print_str("No Data");
        break;
    case XFER_DATA_IN:
        print_str("Data In");
        break;
    case XFER_DATA_OUT:
        print_str("Data Out");
        break;
    default:
        print_str("Unknown");
        break;
    }
    print_str("\n");
    // TFRs:
    print_str("\tTask File Registers:\n");
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        printf("\t[FeatureExt] = %02" PRIX8 "h\n", ataCommandOptions->tfr.Feature48);
    }
    printf("\t[Feature] = %02" PRIX8 "h\n", ataCommandOptions->tfr.ErrorFeature);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        printf("\t[CountExt] = %02" PRIX8 "h\n", ataCommandOptions->tfr.SectorCount48);
    }
    printf("\t[Count] = %02" PRIX8 "h\n", ataCommandOptions->tfr.SectorCount);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        printf("\t[LBA Lo Ext] = %02" PRIX8 "h\n", ataCommandOptions->tfr.LbaLow48);
    }
    printf("\t[LBA Lo] = %02" PRIX8 "h\n", ataCommandOptions->tfr.LbaLow);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        printf("\t[LBA Mid Ext] = %02" PRIX8 "h\n", ataCommandOptions->tfr.LbaMid48);
    }
    printf("\t[LBA Mid] = %02" PRIX8 "h\n", ataCommandOptions->tfr.LbaMid);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        printf("\t[LBA Hi Ext] = %02" PRIX8 "h\n", ataCommandOptions->tfr.LbaHi48);
    }
    printf("\t[LBA Hi] = %02" PRIX8 "h\n", ataCommandOptions->tfr.LbaHi);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        // AUX and ICC registers
        printf("\t[ICC] = %02" PRIX8 "h\n", ataCommandOptions->tfr.icc);
        printf("\t[Aux (7:0)] = %02" PRIX8 "h\n", ataCommandOptions->tfr.aux1);
        printf("\t[Aux (15:8)] = %02" PRIX8 "h\n", ataCommandOptions->tfr.aux2);
        printf("\t[Aux (23:16)] = %02" PRIX8 "h\n", ataCommandOptions->tfr.aux3);
        printf("\t[Aux (31:24)] = %02" PRIX8 "h\n", ataCommandOptions->tfr.aux4);
    }
    printf("\t[DeviceHead] = %02" PRIX8 "h\n", ataCommandOptions->tfr.DeviceHead);
    printf("\t[Command] = %02" PRIX8 "h\n", ataCommandOptions->tfr.CommandStatus);
    // printf("\t[Device Control] = %02"PRIX8"h\n", ataCommandOptions->tfr.DeviceControl);
    print_str("\n");
}

// Device-aware version that supports verbose output redirection
OPENSEA_TRANSPORT_API void print_tDevice_Verbose_ATA_Command_Information(const tDevice* M_NONNULL device,
                                                                         eVerbosityLevels         verboseLevel,
                                                                         const ataPassthroughCommand* M_NONNULL
                                                                             ataCommandOptions)
{
    print_tDevice_Verbose_String(device, verboseLevel, "Sending SAT ATA Pass-Through Command:\n");
    // protocol
    print_tDevice_Verbose_String(device, verboseLevel, "\tProtocol: ");
    switch (ataCommandOptions->commadProtocol)
    {
    case ATA_PROTOCOL_PIO:
        print_tDevice_Verbose_String(device, verboseLevel, "PIO");
        break;
    case ATA_PROTOCOL_DMA:
        print_tDevice_Verbose_String(device, verboseLevel, "DMA");
        break;
    case ATA_PROTOCOL_NO_DATA:
        print_tDevice_Verbose_String(device, verboseLevel, "NON-Data");
        break;
    case ATA_PROTOCOL_DEV_RESET:
        print_tDevice_Verbose_String(device, verboseLevel, "Device Reset");
        break;
    case ATA_PROTOCOL_DEV_DIAG:
        print_tDevice_Verbose_String(device, verboseLevel, "Device Diagnostic");
        break;
    case ATA_PROTOCOL_DMA_QUE:
        print_tDevice_Verbose_String(device, verboseLevel, "DMA Queued");
        break;
    case ATA_PROTOCOL_PACKET:
    case ATA_PROTOCOL_PACKET_DMA:
        print_tDevice_Verbose_String(device, verboseLevel, "Packet");
        break;
    case ATA_PROTOCOL_DMA_FPDMA:
        print_tDevice_Verbose_String(device, verboseLevel, "FPDMA");
        break;
    case ATA_PROTOCOL_SOFT_RESET:
        print_tDevice_Verbose_String(device, verboseLevel, "Soft Reset");
        break;
    case ATA_PROTOCOL_HARD_RESET:
        print_tDevice_Verbose_String(device, verboseLevel, "Hard Reset");
        break;
    case ATA_PROTOCOL_RET_INFO:
        print_tDevice_Verbose_String(device, verboseLevel, "Return Response Information");
        break;
    case ATA_PROTOCOL_UDMA:
        print_tDevice_Verbose_String(device, verboseLevel, "UDMA");
        break;
    default:
        break;
    }
    print_tDevice_Verbose_String(device, verboseLevel, "\n");
    print_tDevice_Verbose_String(device, verboseLevel, "\tData Direction: ");
    // Data Direction:
    switch (ataCommandOptions->commandDirection)
    {
    case XFER_NO_DATA:
        print_tDevice_Verbose_String(device, verboseLevel, "No Data");
        break;
    case XFER_DATA_IN:
        print_tDevice_Verbose_String(device, verboseLevel, "Data In");
        break;
    case XFER_DATA_OUT:
        print_tDevice_Verbose_String(device, verboseLevel, "Data Out");
        break;
    default:
        print_tDevice_Verbose_String(device, verboseLevel, "Unknown");
        break;
    }
    print_tDevice_Verbose_String(device, verboseLevel, "\n");
    // TFRs:
    print_tDevice_Verbose_String(device, verboseLevel, "\tTask File Registers:\n");
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[FeatureExt] = %02" PRIX8 "h\n",
                                               ataCommandOptions->tfr.Feature48);
    }
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[Feature] = %02" PRIX8 "h\n",
                                           ataCommandOptions->tfr.ErrorFeature);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[CountExt] = %02" PRIX8 "h\n",
                                               ataCommandOptions->tfr.SectorCount48);
    }
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[Count] = %02" PRIX8 "h\n",
                                           ataCommandOptions->tfr.SectorCount);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[LBA Lo Ext] = %02" PRIX8 "h\n",
                                               ataCommandOptions->tfr.LbaLow48);
    }
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[LBA Lo] = %02" PRIX8 "h\n",
                                           ataCommandOptions->tfr.LbaLow);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[LBA Mid Ext] = %02" PRIX8 "h\n",
                                               ataCommandOptions->tfr.LbaMid48);
    }
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[LBA Mid] = %02" PRIX8 "h\n",
                                           ataCommandOptions->tfr.LbaMid);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[LBA Hi Ext] = %02" PRIX8 "h\n",
                                               ataCommandOptions->tfr.LbaHi48);
    }
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[LBA Hi] = %02" PRIX8 "h\n",
                                           ataCommandOptions->tfr.LbaHi);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        // AUX and ICC registers
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[ICC] = %02" PRIX8 "h\n",
                                               ataCommandOptions->tfr.icc);
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[Aux (7:0)] = %02" PRIX8 "h\n",
                                               ataCommandOptions->tfr.aux1);
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[Aux (15:8)] = %02" PRIX8 "h\n",
                                               ataCommandOptions->tfr.aux2);
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[Aux (23:16)] = %02" PRIX8 "h\n",
                                               ataCommandOptions->tfr.aux3);
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[Aux (31:24)] = %02" PRIX8 "h\n",
                                               ataCommandOptions->tfr.aux4);
    }
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[DeviceHead] = %02" PRIX8 "h\n",
                                           ataCommandOptions->tfr.DeviceHead);
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[Command] = %02" PRIX8 "h\n",
                                           ataCommandOptions->tfr.CommandStatus);
    // print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[Device Control] = %02" PRIX8 "h\n",
    // ataCommandOptions->tfr.DeviceControl);
    print_tDevice_Verbose_String(device, verboseLevel, "\n");
    flush_tDevice_Verbose_Stream(device);
}

// is this a read/write command that the rtfr output needs to know might report a bit specific to these commands
// ex: corrected data (old) or alignment error or address mark not found (old)
// NOTE: Streaming cmds not included in here!
// This is only meant for use printing out error bits at this time!
static bool is_User_Data_Access_Command(const ataPassthroughCommand* ataCommandOptions)
{
    bool userDataAccess = false;
    if (ataCommandOptions)
    {
        switch (ataCommandOptions->tfr.CommandStatus)
        {
        case ATA_READ_SECT:
        case ATA_READ_SECT_NORETRY:
        case ATA_READ_SECT_EXT:
        case ATA_READ_DMA_EXT:
        case ATA_READ_DMA_QUE_EXT:
        case ATA_READ_READ_MULTIPLE_EXT:
        case ATA_WRITE_SECT:
        case ATA_WRITE_SECT_NORETRY:
        case ATA_WRITE_SECT_EXT:
        case ATA_WRITE_DMA_EXT:
        case ATA_WRITE_DMA_QUE_EXT:
        case ATA_WRITE_MULTIPLE_EXT:
        case ATA_WRITE_SECTV_RETRY: // write & verify...old. ATA, ATA2, ATA3, then obsolete ever since then
        case ATA_WRITE_DMA_FUA_EXT:
        case ATA_WRITE_DMA_QUE_FUA_EXT:
        case ATA_READ_VERIFY_RETRY:
        case ATA_READ_VERIFY_NORETRY:
        case ATA_READ_VERIFY_EXT:
        case ATA_READ_FPDMA_QUEUED_CMD:
        case ATA_WRITE_FPDMA_QUEUED_CMD:
        case ATA_SEEK_CMD:
        case ATA_READ_MULTIPLE_CMD:
        case ATA_WRITE_MULTIPLE_CMD:
        case ATA_READ_DMA_QUEUED_CMD:
        case ATA_READ_DMA_RETRY_CMD:
        case ATA_READ_DMA_NORETRY:
        case ATA_WRITE_DMA_RETRY_CMD:
        case ATA_WRITE_DMA_NORETRY:
        case ATA_WRITE_DMA_QUEUED_CMD:
        case ATA_WRITE_MULTIPLE_FUA_EXT:
            userDataAccess = true;
            break;
        case ATA_READ_BUF_DMA:
            // case ATA_LEGACY_WRITE_SAME:
            // special case: opcode was reused from old write same to read buf DMA
            // check command fields to figure out which command this is.
            // write same was in ATA and ATA2 and obsolete in ATA 3 and retired until reuse for read buf DMA
            if (ataCommandOptions->commandDirection == XFER_DATA_OUT &&
                ataCommandOptions->commadProtocol ==
                    ATA_PROTOCOL_PIO) // this seems like the easiest way to figure out which command it is -TJE
            {
                userDataAccess = true;
            }
            break;
        case ATA_NOP_CMD:
        case ATA_CFA_REQUEST_SENSE:
        case ATASET:
        case ATA_DATA_SET_MANAGEMENT_CMD:
        case ATA_DATA_SET_MANAGEMENT_XL_CMD:
        case ATA_DEV_RESET:
        case ATA_REQUEST_SENSE_DATA:
        case ATA_RECALIBRATE_CMD:
        case ATA_GET_PHYSICAL_ELEMENT_STATUS:
        case ATA_READ_LONG_RETRY_CMD:
        case ATA_READ_LONG_NORETRY:
        case ATA_READ_MAX_ADDRESS_EXT:
        case ATA_READ_STREAM_DMA_EXT:
        case ATA_READ_STREAM_EXT:
        case ATA_READ_LOG_EXT:
        case ATA_WRITE_LONG_RETRY_CMD:
        case ATA_WRITE_LONG_NORETRY:
        case ATA_SET_MAX_EXT:
        case ATA_CFA_WRITE_SECTORS_WITHOUT_ERASE:
        case ATA_WRITE_STREAM_DMA_EXT:
        case ATA_WRITE_STREAM_EXT:
        case ATA_WRITE_LOG_EXT_CMD:
        case ATA_ZEROS_EXT:
        case ATA_WRITE_UNCORRECTABLE_EXT:
        case ATA_READ_LOG_EXT_DMA:
        case ATA_ZONE_MANAGEMENT_IN:
        case ATA_FORMAT_TRACK_CMD:
        case ATA_CONFIGURE_STREAM:
        case ATA_WRITE_LOG_EXT_DMA:
        case ATA_TRUSTED_NON_DATA:
        case ATA_TRUSTED_RECEIVE:
        case ATA_TRUSTED_RECEIVE_DMA:
        case ATA_TRUSTED_SEND:
        case ATA_TRUSTED_SEND_DMA:
        case ATA_FPDMA_NON_DATA:
        case ATA_SEND_FPDMA:
        case ATA_RECEIVE_FPDMA:
        case ATA_SET_DATE_AND_TIME_EXT:
        case ATA_ACCESSABLE_MAX_ADDR:
        case ATA_REMOVE_AND_TRUNCATE:
        case ATA_RESTORE_AND_REBUILD:
        case ATA_CFA_TRANSLATE_SECTOR:
        case ATA_EXEC_DRV_DIAG:
        case ATA_INIT_DRV_PARAM:
        case ATA_DOWNLOAD_MICROCODE_CMD:
        case ATA_DOWNLOAD_MICROCODE_DMA:
        case ATA_LEGACY_ALT_STANDBY_IMMEDIATE:
        case ATA_LEGACY_ALT_IDLE_IMMEDIATE:
        case ATA_LEGACY_ALT_STANDBY:
        case ATA_LEGACY_ALT_IDLE:
        case ATA_LEGACY_ALT_CHECK_POWER_MODE:
        case ATA_LEGACY_ALT_SLEEP:
        case ATA_ZONE_MANAGEMENT_OUT:
        case ATAPI_COMMAND:
        case ATAPI_IDENTIFY:
        case ATA_SMART_CMD:
        case ATA_DCO:
        case ATA_SET_SECTOR_CONFIG_EXT:
        case ATA_SANITIZE:
        case ATA_NV_CACHE:
        case ATA_CFA_EXTENDED_IDENTIFY:
        case ATA_CFA_KEY_MANAGEMENT:
        case ATA_CFA_STREAMING_PERFORMANCE:
        case ATA_CFA_ERASE_SECTORS:
        case ATA_SET_MULTIPLE:
        case ATA_CFA_WRITE_MULTIPLE_WITHOUT_ERASE:
        case ATA_GET_MEDIA_STATUS:
        case ATA_ACK_MEDIA_CHANGE:
        case ATA_POST_BOOT:
        case ATA_PRE_BOOT:
        case ATA_DOOR_LOCK_CMD:
        case ATA_DOOR_UNLOCK_CMD:
        case ATA_STANDBY_IMMD:
        case ATA_IDLE_IMMEDIATE_CMD:
        case ATA_STANDBY_CMD:
        case ATA_IDLE_CMD:
        case ATA_READ_BUF:
        case ATA_CHECK_POWER_MODE_CMD:
        case ATA_SLEEP_CMD:
        case ATA_FLUSH_CACHE_CMD:
        case ATA_WRITE_BUF:
        case ATA_FLUSH_CACHE_EXT:
        case ATA_WRITE_BUF_DMA:
        case ATA_IDENTIFY:
        case ATA_MEDIA_EJECT:
        case ATA_IDENTIFY_DMA:
        case ATA_SET_FEATURE:
        case ATA_SECURITY_SET_PASS:
        case ATA_SECURITY_UNLOCK_CMD:
        case ATA_SECURITY_ERASE_PREP:
        case ATA_SECURITY_ERASE_UNIT_CMD:
        case ATA_SECURITY_FREEZE_LOCK_CMD: // also CFA wear level, but both of these will be false
        case ATA_SECURITY_DISABLE_PASS:
        case ATA_LEGACY_TRUSTED_RECEIVE:
        case ATA_READ_MAX_ADDRESS:
        case ATA_SET_MAX:
        case ATA_LEGACY_TRUSTED_SEND:
        case ATA_SEEK_EXT: // this is VU so not including with above commands
            break;
        }
    }
    return userDataAccess;
}

static bool is_Streaming_Command(const ataPassthroughCommand* ataCommandOptions)
{
    bool isStreaming = false;
    if (ataCommandOptions)
    {
        switch (ataCommandOptions->tfr.CommandStatus)
        {
        case ATA_READ_STREAM_DMA_EXT:
        case ATA_READ_STREAM_EXT:
        case ATA_WRITE_STREAM_DMA_EXT:
        case ATA_WRITE_STREAM_EXT:
        case ATA_CONFIGURE_STREAM:
            isStreaming = true;
            break;
        default:
            break;
        }
    }
    return isStreaming;
}

// added interpretation of status and error fields to print out more info and make it easier to interpret results
// This is not perfect, but a good enhancement to the output.
// Note that not all combinations of bits are handled. Specifically some ATAPI specific meanings are not handled right
// now. Support for old commands and old bits may not be fully functional, but it should cover most cases.
// TODO: Better ATAPI support
// TODO: Use supported ATA versions from identify (not just most recent, but anything with a bit set) to help better
// identify some status and error outputs
//       ex: bad block for ATA1, corr for up to ata 3 (or so), etc
M_DEPRECATED_REASON("Use print_tDevice_Verbose_ATA_Command_Result_Information instead")
OPENSEA_TRANSPORT_API void print_Verbose_ATA_Command_Result_Information(const ataPassthroughCommand* M_NONNULL
                                                                                                 ataCommandOptions,
                                                                        const tDevice* M_NONNULL device)
{
    print_str("Return Task File Registers:\n");
    printf("\t[Error] = %02" PRIX8 "h\n", ataCommandOptions->rtfr.error);
    if (ataCommandOptions->rtfr.status & ATA_STATUS_BIT_ERROR) // assuming NOT a packet command
    {
        // print out error bit meanings
        // bit7 means either bad block (really old - ATA-1) or interface CRC error
        if (ataCommandOptions->rtfr.error & BIT7)
        {
            // CRC error will only be possible to detect with SATA or UDMA transfers
            // NOTE: Since some translators only allow SAT set to DMA, need to make sure drive's mode is UDMA and
            // protocol can be DMA. Not perfect and can be further improved
            if (is_SATA(device) || (get_tDevice_ATA_DMA_Mode(device) == ATA_DMA_MODE_UDMA &&
                                    (ataCommandOptions->commadProtocol == ATA_PROTOCOL_UDMA ||
                                     ataCommandOptions->commadProtocol == ATA_PROTOCOL_DMA)))
            {
                print_str("\t\tInterface CRC error\n");
            }
            else if (is_User_Data_Access_Command(ataCommandOptions))
            {
                print_str("\t\tBad Block (?)\n");
            }
            else
            {
                print_str("\t\tUnknown Error bit 7\n");
            }
        }
        // bit6 means either uncorrectable data or write protected (removable medium)
        if (ataCommandOptions->rtfr.error & BIT5)
        {
            if (is_Removable_Media(device))
            {
                print_str("\t\tWrite Protected\n");
            }
            else
            {
                print_str("\t\tUncorrectable Data\n");
            }
        }
        // bit5 means media change
        if (ataCommandOptions->rtfr.error & ATA_ERROR_BIT_MEDIA_CHANGE) // atapi only
        {
            print_str("\t\tMedia Change\n");
        }
        // bit 4 means id not found
        if (ataCommandOptions->rtfr.error & ATA_ERROR_BIT_ID_NOT_FOUND)
        {
            print_str("\t\tID Not Found\n");
        }
        // bit3 means media change request
        if (ataCommandOptions->rtfr.error & ATA_ERROR_BIT_MEDIA_CHANGE_REQUEST) // atapi only
        {
            print_str("\t\tMedia Change\n");
        }
        // bit2 means abort
        if (ataCommandOptions->rtfr.error & ATA_ERROR_BIT_ABORT)
        {
            print_str("\t\tAbort\n");
        }
        // Bit 1 can mean Track zero not found, end of media, no media
        if (ataCommandOptions->rtfr.error & BIT1)
        {
            if (ataCommandOptions->tfr.CommandStatus == ATA_RECALIBRATE_CMD)
            {
                print_str("\t\tTrack 0 not found\n");
            }
            else if (ataCommandOptions->tfr.CommandStatus == ATA_NV_CACHE &&
                     ataCommandOptions->tfr.ErrorFeature == NV_ADD_LBAS_TO_NV_CACHE_PINNED_SET)
            {
                print_str("\t\tInsufficient LBA Range Entries Remaining\n");
            }
            else if (is_Removable_Media(device))
            {
                print_str("\t\tNo Media\n");
            }
            // atapi = end of media
            else
            {
                print_str("\t\tUnknown Error Bit 1\n");
            }
        }
        // bit 0 can mean various things depending on the command that was issued
        if (ataCommandOptions->rtfr.error & BIT0)
        {
            // address mark not found or command completion time out (streaming)
            // address mark not found basically matched ID not found being set...or when it should be set (LBA/CHS user
            // data access commands, but not seek)
            if (is_Streaming_Command(ataCommandOptions))
            {
                print_str("\t\tCommand Completion Time out (Streaming)\n");
            }
            // more checks for specific commands here
            // nv cache commands
            else if (ataCommandOptions->tfr.CommandStatus == ATA_NV_CACHE &&
                     ataCommandOptions->tfr.ErrorFeature == NV_ADD_LBAS_TO_NV_CACHE_PINNED_SET)
            {
                print_str("\t\tInsufficient NV Cache Space\n");
            }
            else if (ataCommandOptions->tfr.CommandStatus == ATA_NV_CACHE &&
                     ataCommandOptions->tfr.ErrorFeature == NV_REMOVE_LBAS_FROM_NV_CACHE_PINNED_SET)
            {
                print_str("\t\tAttempted Partial Range Removal\n");
            }
            else if (is_User_Data_Access_Command(ataCommandOptions) &&
                     ataCommandOptions->tfr.CommandStatus != ATA_SEEK_CMD)
            {
                // if this is also set, for a user data access, possibly the old address mark not found bit
                // not: does not apply to old seek commands
                print_str("\t\tAddress Mark Not Found\n");
            }
            // TODO: atapi illegal length indicator and media error
            else
            {
                print_str("\t\tUnknown Error Bit 0\n");
            }
        }
    }
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        printf("\t[Count Ext] = %02" PRIX8 "h\n", ataCommandOptions->rtfr.secCntExt);
    }
    printf("\t[Count] = %02" PRIX8 "h\n", ataCommandOptions->rtfr.secCnt);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        printf("\t[LBA Lo Ext] = %02" PRIX8 "h\n", ataCommandOptions->rtfr.lbaLowExt);
    }
    printf("\t[LBA Lo] = %02" PRIX8 "h\n", ataCommandOptions->rtfr.lbaLow);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        printf("\t[LBA Mid Ext] = %02" PRIX8 "h\n", ataCommandOptions->rtfr.lbaMidExt);
    }
    printf("\t[LBA Mid] = %02" PRIX8 "h\n", ataCommandOptions->rtfr.lbaMid);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        printf("\t[LBA Hi Ext] = %02" PRIX8 "h\n", ataCommandOptions->rtfr.lbaHiExt);
    }
    printf("\t[LBA Hi] = %02" PRIX8 "h\n", ataCommandOptions->rtfr.lbaHi);
    printf("\t[Device] = %02" PRIX8 "h\n", ataCommandOptions->rtfr.device);
    printf("\t[Status] = %02" PRIX8 "h\n", ataCommandOptions->rtfr.status);
    // Bit 7 is busy (unlikely to actually see this returned)
    if (ataCommandOptions->commadProtocol != ATA_PROTOCOL_DMA_FPDMA &&
        ataCommandOptions->commadProtocol != ATA_PROTOCOL_DMA_QUE &&
        ataCommandOptions->rtfr.status & ATA_STATUS_BIT_BUSY)
    {
        print_str("\t\tBusy\n");
    }
    // Bit 6 is ready
    if (ataCommandOptions->rtfr.status & ATA_STATUS_BIT_READY)
    {
        print_str("\t\tReady\n");
    }
    // bit5 is device fault, or stream error
    // Stream error only for streaming feature commands and read/write continuos set to 1 in the command
    if ((ataCommandOptions->tfr.CommandStatus == ATA_WRITE_STREAM_DMA_EXT ||
         ataCommandOptions->tfr.CommandStatus == ATA_WRITE_STREAM_EXT ||
         ataCommandOptions->tfr.CommandStatus == ATA_READ_STREAM_DMA_EXT ||
         ataCommandOptions->tfr.CommandStatus == ATA_READ_STREAM_EXT) &&
        ataCommandOptions->tfr.ErrorFeature & BIT6) // read or write continuous must be set!
    {
        print_str("\t\tStream Error\n");
    }
    else if (ataCommandOptions->rtfr.status & ATA_STATUS_BIT_DEVICE_FAULT)
    {
        print_str("\t\tDevice Fault\n");
    }
    // Bit 4 can be seek complete, service (dma queued), or deferred write error
    if (ataCommandOptions->rtfr.status & BIT4)
    {
        if (ataCommandOptions->commadProtocol == ATA_PROTOCOL_DMA_QUE)
        {
            print_str("\t\tService\n");
        }
        else if (ataCommandOptions->tfr.CommandStatus == ATA_WRITE_STREAM_DMA_EXT ||
                 ataCommandOptions->tfr.CommandStatus == ATA_WRITE_STREAM_EXT)
        {
            print_str("\t\tDeferred Write Error\n");
        }
        else
        {
            print_str("\t\tSeek Complete\n");
        }
    }
    if (ataCommandOptions->rtfr.status & ATA_STATUS_BIT_DATA_REQUEST)
    {
        print_str("\t\tData Request\n");
    }
    // Bit 2 is either corrected data or alignment error.
    //       corrected data only for read user data access
    //       alignment only for writes
    if (ataCommandOptions->rtfr.status & BIT2)
    {
        if (is_User_Data_Access_Command(ataCommandOptions))
        {
            // corr only for reads and alignment only for writes???
            if (ataCommandOptions->commandDirection == XFER_DATA_IN)
            {
                print_str("\t\tCorrected Data\n");
            }
            else if (ataCommandOptions->commandDirection == XFER_DATA_OUT)
            {
                // todo: alignment error needs lps misalignment reporting to be supported and error reporting set to 01b
                // or 10b and only on write commands
                print_str("\t\tAlignment Error\n");
            }
            else
            {
                print_str("\t\tUnknown Status bit 2 (CORR or ALIGNMENT?)\n");
            }
        }
        else
        {
            print_str("\t\tUnknown Status bit 2 (CORR or ALIGNMENT?)\n");
        }
    }
    // Bit 1 is either index (flips with rev) or sense data available. Sense data reporting must at least be supported
    // for this one to be useful
    if (ataCommandOptions->rtfr.status & BIT1)
    {
        if (device->drive_info.ata_Options.senseDataReportingEnabled)
        {
            print_str("\t\tSense Data Available\n");
        }
        else
        {
            print_str("\t\tUnknown Status bit 1\n");
        }
    }
    // Bit 0 is error...or for ATAPI it will be check condition Packet commands only
    if (ataCommandOptions->rtfr.status & ATA_STATUS_BIT_ERROR) // assuming not ATAPI
    {
        print_str("\t\tError\n");
    }

    print_str("\n");
}

// Device-aware version that supports verbose output redirection
OPENSEA_TRANSPORT_API void print_tDevice_Verbose_ATA_Command_Result_Information(const tDevice* M_NONNULL device,
                                                                                eVerbosityLevels         verboseLevel,
                                                                                const ataPassthroughCommand* M_NONNULL
                                                                                    ataCommandOptions)
{
    print_tDevice_Verbose_String(device, verboseLevel, "Return Task File Registers:\n");
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[Error] = %02" PRIX8 "h\n",
                                           ataCommandOptions->rtfr.error);
    if (ataCommandOptions->rtfr.status & ATA_STATUS_BIT_ERROR) // assuming NOT a packet command
    {
        // print out error bit meanings
        // bit7 means either bad block (really old - ATA-1) or interface CRC error
        if (ataCommandOptions->rtfr.error & BIT7)
        {
            // CRC error will only be possible to detect with SATA or UDMA transfers
            // NOTE: Since some translators only allow SAT set to DMA, need to make sure drive's mode is UDMA and
            // protocol can be DMA. Not perfect and can be further improved
            if (is_SATA(device) || (get_tDevice_ATA_DMA_Mode(device) == ATA_DMA_MODE_UDMA &&
                                    (ataCommandOptions->commadProtocol == ATA_PROTOCOL_UDMA ||
                                     ataCommandOptions->commadProtocol == ATA_PROTOCOL_DMA)))
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tInterface CRC error\n");
            }
            else if (is_User_Data_Access_Command(ataCommandOptions))
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tBad Block (?)\n");
            }
            else
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tUnknown Error bit 7\n");
            }
        }
        // bit6 means either uncorrectable data or write protected (removable medium)
        if (ataCommandOptions->rtfr.error & BIT5)
        {
            if (is_Removable_Media(device))
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tWrite Protected\n");
            }
            else
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tUncorrectable Data\n");
            }
        }
        // bit5 means media change
        if (ataCommandOptions->rtfr.error & ATA_ERROR_BIT_MEDIA_CHANGE) // atapi only
        {
            print_tDevice_Verbose_String(device, verboseLevel, "\t\tMedia Change\n");
        }
        // bit 4 means id not found
        if (ataCommandOptions->rtfr.error & ATA_ERROR_BIT_ID_NOT_FOUND)
        {
            print_tDevice_Verbose_String(device, verboseLevel, "\t\tID Not Found\n");
        }
        // bit3 means media change request
        if (ataCommandOptions->rtfr.error & ATA_ERROR_BIT_MEDIA_CHANGE_REQUEST) // atapi only
        {
            print_tDevice_Verbose_String(device, verboseLevel, "\t\tMedia Change\n");
        }
        // bit2 means abort
        if (ataCommandOptions->rtfr.error & ATA_ERROR_BIT_ABORT)
        {
            print_tDevice_Verbose_String(device, verboseLevel, "\t\tAbort\n");
        }
        // Bit 1 can mean Track zero not found, end of media, no media
        if (ataCommandOptions->rtfr.error & BIT1)
        {
            if (ataCommandOptions->tfr.CommandStatus == ATA_RECALIBRATE_CMD)
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tTrack 0 not found\n");
            }
            else if (ataCommandOptions->tfr.CommandStatus == ATA_NV_CACHE &&
                     ataCommandOptions->tfr.ErrorFeature == NV_ADD_LBAS_TO_NV_CACHE_PINNED_SET)
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tInsufficient LBA Range Entries Remaining\n");
            }
            else if (is_Removable_Media(device))
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tNo Media\n");
            }
            // atapi = end of media
            else
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tUnknown Error Bit 1\n");
            }
        }
        // bit 0 can mean various things depending on the command that was issued
        if (ataCommandOptions->rtfr.error & BIT0)
        {
            // address mark not found or command completion time out (streaming)
            // address mark not found basically matched ID not found being set...or when it should be set (LBA/CHS user
            // data access commands, but not seek)
            if (is_Streaming_Command(ataCommandOptions))
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tCommand Completion Time out (Streaming)\n");
            }
            // more checks for specific commands here
            // nv cache commands
            else if (ataCommandOptions->tfr.CommandStatus == ATA_NV_CACHE &&
                     ataCommandOptions->tfr.ErrorFeature == NV_ADD_LBAS_TO_NV_CACHE_PINNED_SET)
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tInsufficient NV Cache Space\n");
            }
            else if (ataCommandOptions->tfr.CommandStatus == ATA_NV_CACHE &&
                     ataCommandOptions->tfr.ErrorFeature == NV_REMOVE_LBAS_FROM_NV_CACHE_PINNED_SET)
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tAttempted Partial Range Removal\n");
            }
            else if (is_User_Data_Access_Command(ataCommandOptions) &&
                     ataCommandOptions->tfr.CommandStatus != ATA_SEEK_CMD)
            {
                // if this is also set, for a user data access, possibly the old address mark not found bit
                // not: does not apply to old seek commands
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tAddress Mark Not Found\n");
            }
            // TODO: atapi illegal length indicator and media error
            else
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tUnknown Error Bit 0\n");
            }
        }
    }
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[Count Ext] = %02" PRIX8 "h\n",
                                               ataCommandOptions->rtfr.secCntExt);
    }
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[Count] = %02" PRIX8 "h\n",
                                           ataCommandOptions->rtfr.secCnt);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[LBA Lo Ext] = %02" PRIX8 "h\n",
                                               ataCommandOptions->rtfr.lbaLowExt);
    }
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[LBA Lo] = %02" PRIX8 "h\n",
                                           ataCommandOptions->rtfr.lbaLow);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[LBA Mid Ext] = %02" PRIX8 "h\n",
                                               ataCommandOptions->rtfr.lbaMidExt);
    }
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[LBA Mid] = %02" PRIX8 "h\n",
                                           ataCommandOptions->rtfr.lbaMid);
    if (ataCommandOptions->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE ||
        ataCommandOptions->commandType == ATA_CMD_TYPE_COMPLETE_TASKFILE)
    {
        print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[LBA Hi Ext] = %02" PRIX8 "h\n",
                                               ataCommandOptions->rtfr.lbaHiExt);
    }
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[LBA Hi] = %02" PRIX8 "h\n",
                                           ataCommandOptions->rtfr.lbaHi);
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[Device] = %02" PRIX8 "h\n",
                                           ataCommandOptions->rtfr.device);
    print_tDevice_Verbose_Formatted_String(device, verboseLevel, "\t[Status] = %02" PRIX8 "h\n",
                                           ataCommandOptions->rtfr.status);
    // Bit 7 is busy (unlikely to actually see this returned)
    if (ataCommandOptions->commadProtocol != ATA_PROTOCOL_DMA_FPDMA &&
        ataCommandOptions->commadProtocol != ATA_PROTOCOL_DMA_QUE &&
        ataCommandOptions->rtfr.status & ATA_STATUS_BIT_BUSY)
    {
        print_tDevice_Verbose_String(device, verboseLevel, "\t\tBusy\n");
    }
    // Bit 6 is ready
    if (ataCommandOptions->rtfr.status & ATA_STATUS_BIT_READY)
    {
        print_tDevice_Verbose_String(device, verboseLevel, "\t\tReady\n");
    }
    // bit5 is device fault, or stream error
    // Stream error only for streaming feature commands and read/write continuos set to 1 in the command
    if ((ataCommandOptions->tfr.CommandStatus == ATA_WRITE_STREAM_DMA_EXT ||
         ataCommandOptions->tfr.CommandStatus == ATA_WRITE_STREAM_EXT ||
         ataCommandOptions->tfr.CommandStatus == ATA_READ_STREAM_DMA_EXT ||
         ataCommandOptions->tfr.CommandStatus == ATA_READ_STREAM_EXT) &&
        ataCommandOptions->tfr.ErrorFeature & BIT6) // read or write continuous must be set!
    {
        print_tDevice_Verbose_String(device, verboseLevel, "\t\tStream Error\n");
    }
    else if (ataCommandOptions->rtfr.status & ATA_STATUS_BIT_DEVICE_FAULT)
    {
        print_tDevice_Verbose_String(device, verboseLevel, "\t\tDevice Fault\n");
    }
    // Bit 4 can be seek complete, service (dma queued), or deferred write error
    if (ataCommandOptions->rtfr.status & BIT4)
    {
        if (ataCommandOptions->commadProtocol == ATA_PROTOCOL_DMA_QUE)
        {
            print_tDevice_Verbose_String(device, verboseLevel, "\t\tService\n");
        }
        else if (ataCommandOptions->tfr.CommandStatus == ATA_WRITE_STREAM_DMA_EXT ||
                 ataCommandOptions->tfr.CommandStatus == ATA_WRITE_STREAM_EXT)
        {
            print_tDevice_Verbose_String(device, verboseLevel, "\t\tDeferred Write Error\n");
        }
        else
        {
            print_tDevice_Verbose_String(device, verboseLevel, "\t\tSeek Complete\n");
        }
    }
    if (ataCommandOptions->rtfr.status & ATA_STATUS_BIT_DATA_REQUEST)
    {
        print_tDevice_Verbose_String(device, verboseLevel, "\t\tData Request\n");
    }
    // Bit 2 is either corrected data or alignment error.
    //       corrected data only for read user data access
    //       alignment only for writes
    if (ataCommandOptions->rtfr.status & BIT2)
    {
        if (is_User_Data_Access_Command(ataCommandOptions))
        {
            // corr only for reads and alignment only for writes???
            if (ataCommandOptions->commandDirection == XFER_DATA_IN)
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tCorrected Data\n");
            }
            else if (ataCommandOptions->commandDirection == XFER_DATA_OUT)
            {
                // todo: alignment error needs lps misalignment reporting to be supported and error reporting set to 01b
                // or 10b and only on write commands
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tAlignment Error\n");
            }
            else
            {
                print_tDevice_Verbose_String(device, verboseLevel, "\t\tUnknown Status bit 2 (CORR or ALIGNMENT?)\n");
            }
        }
        else
        {
            print_tDevice_Verbose_String(device, verboseLevel, "\t\tUnknown Status bit 2 (CORR or ALIGNMENT?)\n");
        }
    }
    // Bit 1 is either index (flips with rev) or sense data available. Sense data reporting must at least be supported
    // for this one to be useful
    if (ataCommandOptions->rtfr.status & BIT1)
    {
        if (device->drive_info.ata_Options.senseDataReportingEnabled)
        {
            print_tDevice_Verbose_String(device, verboseLevel, "\t\tSense Data Available\n");
        }
        else
        {
            print_tDevice_Verbose_String(device, verboseLevel, "\t\tUnknown Status bit 1\n");
        }
    }
    // Bit 0 is error...or for ATAPI it will be check condition Packet commands only
    if (ataCommandOptions->rtfr.status & ATA_STATUS_BIT_ERROR) // assuming not ATAPI
    {
        print_tDevice_Verbose_String(device, verboseLevel, "\t\tError\n");
    }

    print_tDevice_Verbose_String(device, verboseLevel, "\n");
    flush_tDevice_Verbose_Stream(device);
}

OPENSEA_TRANSPORT_API uint8_t calculate_ATA_Checksum(const uint8_t* M_NONNULL ptrData)
{
    uint32_t checksum = UINT32_C(0);
    uint32_t counter  = UINT32_C(0);

    if (ptrData == M_NULLPTR)
    {
        return UINT8_C(0);
    }

    for (counter = 0; counter < 511; ++counter)
    {
        checksum = checksum + ptrData[counter];
    }
    return M_Byte0(checksum); // (~checksum + 1);//return this? or just the checksum?
}

OPENSEA_TRANSPORT_API bool is_Checksum_Valid(const uint8_t* M_NONNULL ptrData,
                                             uint32_t                 dataSize,
                                             uint32_t* M_NONNULL      firstInvalidSector)
{
    bool     isValid      = false;
    uint32_t checksumCalc = UINT32_C(0);

    if (ptrData == M_NULLPTR || firstInvalidSector == M_NULLPTR)
    {
        return false;
    }

    for (uint32_t blockIter = UINT32_C(0); blockIter < (dataSize / LEGACY_DRIVE_SEC_SIZE); ++blockIter)
    {
        for (uint32_t counter = UINT32_C(0); counter <= 511; ++counter)
        {
            checksumCalc = checksumCalc + ptrData[counter + (blockIter * 512)];
        }
        if (M_Byte0(checksumCalc) == 0)
        {
            isValid = true;
        }
        else
        {
            *firstInvalidSector = blockIter;
            isValid             = false;
            break;
        }
    }
    return isValid;
}

OPENSEA_TRANSPORT_API eReturnValues set_ATA_Checksum_Into_Data_Buffer(uint8_t* M_NONNULL ptrData, uint32_t dataSize)
{
    eReturnValues ret      = SUCCESS;
    uint32_t      checksum = UINT32_C(0);

    if (ptrData == M_NULLPTR)
    {
        return BAD_PARAMETER;
    }

    for (uint32_t blockIter = UINT32_C(0); blockIter < (dataSize / LEGACY_DRIVE_SEC_SIZE); ++blockIter)
    {
        checksum                 = calculate_ATA_Checksum(&ptrData[blockIter]);
        ptrData[blockIter + 511] = (~M_Byte0(checksum) + UINT8_C(1));
    }
    return ret;
}

OPENSEA_TRANSPORT_API bool is_LBA_Mode_Supported(const tDevice* M_NONNULL device)
{
    bool lbaSupported = true;
    if (!(le16_to_host(device->drive_info.IdentifyData.ata.Word049) & BIT9))
    {
        lbaSupported = false;
    }
    return lbaSupported;
}

OPENSEA_TRANSPORT_API bool is_CHS_Mode_Supported(const tDevice* M_NONNULL device)
{
    bool chsSupported = true;
    // Check words 1, 3, 6
    if (le16_to_host(device->drive_info.IdentifyData.ata.Word001) == 0 ||
        le16_to_host(device->drive_info.IdentifyData.ata.Word003) == 0 ||
        le16_to_host(device->drive_info.IdentifyData.ata.Word006) == 0)
    {
        chsSupported = false;
    }

    return chsSupported;
}

static bool is_Current_CHS_Info_Valid(const tDevice* M_NONNULL device)
{
    bool     chsSupported = true;
    uint8_t* identifyPtr  = M_CONST_CAST(uint8_t*, &device->drive_info.IdentifyData.ata.Word000);
    uint32_t userAddressableCapacityCHS =
        M_BytesTo4ByteValue(identifyPtr[117], identifyPtr[116], identifyPtr[115], identifyPtr[114]);
    // Check words 1, 3, 6, 54, 55, 56, 58:57 for values
    if (!(le16_to_host(device->drive_info.IdentifyData.ata.Word053) &
          BIT0) || // if this bit is set, then the current fields are valid. If not, they may or may not be valid
        le16_to_host(device->drive_info.IdentifyData.ata.Word001) == 0 ||
        le16_to_host(device->drive_info.IdentifyData.ata.Word003) == 0 ||
        le16_to_host(device->drive_info.IdentifyData.ata.Word006) == 0 ||
        le16_to_host(device->drive_info.IdentifyData.ata.Word054) == 0 ||
        le16_to_host(device->drive_info.IdentifyData.ata.Word055) == 0 ||
        le16_to_host(device->drive_info.IdentifyData.ata.Word056) == 0 || userAddressableCapacityCHS == 0)
    {
        chsSupported = false;
    }

    return chsSupported;
}

// Code to test LBA to CHS conversion Below
// FILE * chsTest = fopen("chsToLBATest.txt", "w");
// if (chsTest)
//{
//     fprintf(chsTest, "%5s | %2s | %2s - LBA\n", "C", "H", "S");
//     uint32_t cyl = UINT32_C(0);
//     uint16_t head = UINT16_C(0);, sector = 0;
//     for (cyl = 0; cyl < deviceList[deviceIter].drive_info.IdentifyData.ata.Word054; ++cyl)
//     {
//         for (head = 0; head < deviceList[deviceIter].drive_info.IdentifyData.ata.Word055; ++head)
//         {
//             for (sector = 1; sector <= deviceList[deviceIter].drive_info.IdentifyData.ata.Word056; ++sector)
//             {
//                 uint32_t lba = UINT32_C(0);
//                 convert_CHS_To_LBA(&deviceList[deviceIter], cyl, head, sector, &lba);
//                 fprintf(chsTest, "%5" PRIu32 " | %2" PRIu16 " | %2" PRIu16 " - %" PRIu32 "\n", cyl, head, sector,
//                 lba);
//             }
//         }
//     }
//     fflush(chsTest);
//     fclose(chsTest);
// }
//
// FILE *lbaToCHSTest = fopen("lbaToCHSTest.txt", "w");
// if (lbaToCHSTest)
//{
//     fprintf(lbaToCHSTest, "%8s - %5s | %2s | %2s\n", "LBA", "C", "H", "S");
//     for (uint32_t lba = UINT32_C(0); lba < 12706470; ++lba)
//     {
//         uint16_t cylinder = UINT16_C(0);
//         uint8_t head = UINT8_C(0);
//         uint8_t sector = UINT8_C(0);
//         convert_LBA_To_CHS(&deviceList[deviceIter], lba, &cylinder, &head, &sector);
//         fprintf(lbaToCHSTest, "%8" PRIu32 " - %5" PRIu16 " | %2" PRIu8 " | %2" PRIu8 "\n", lba, cylinder, head,
//         sector);
//     }
//     fflush(lbaToCHSTest);
//     fclose(lbaToCHSTest);
// }

//! \def ATA_CHS_SECTOR_NUM_ADJUSTMENT
//! \brief Adjustment value to add to sector number in CHS to LBA and LBA to CHS conversions to account for sector
//! number starting at 1 in CHS, but LBA starting at 0. This is added to the sector number when converting from LBA
//! to CHS, and subtracted from the sector number when converting from CHS to LBA
#define ATA_CHS_SECTOR_NUM_ADJUSTMENT UINT32_C(1)

// device parameter needed so we can see the current CHS configuration and translate properly...
OPENSEA_TRANSPORT_API eReturnValues convert_CHS_To_LBA(const tDevice* M_NONNULL device,
                                                       uint16_t                 cylinder,
                                                       uint8_t                  head,
                                                       uint16_t                 sector,
                                                       uint32_t* M_NONNULL      lba)
{
    eReturnValues ret = SUCCESS;

    if (lba != M_NULLPTR)
    {
        if (is_CHS_Mode_Supported(device))
        {
            uint16_t headsPerCylinder =
                le16_to_host(device->drive_info.IdentifyData.ata.Word055); // from current ID configuration
            uint16_t sectorsPerTrack =
                le16_to_host(device->drive_info.IdentifyData.ata.Word056); // from current ID configuration
            *lba = UINT32_MAX;
            *lba = ((((C_CAST(uint32_t, cylinder)) * C_CAST(uint32_t, headsPerCylinder)) + C_CAST(uint32_t, head)) *
                    C_CAST(uint32_t, sectorsPerTrack)) +
                   C_CAST(uint32_t, sector) - ATA_CHS_SECTOR_NUM_ADJUSTMENT;
        }
        else
        {
            ret = NOT_SUPPORTED;
        }
    }
    else
    {
        ret = BAD_PARAMETER;
    }

    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues convert_LBA_To_CHS(const tDevice* M_NONNULL device,
                                                       uint32_t                 lba,
                                                       uint16_t* M_NONNULL      cylinder,
                                                       uint8_t* M_NONNULL       head,
                                                       uint8_t* M_NONNULL       sector)
{
    eReturnValues ret = SUCCESS;
    lba &= MAX_28_BIT_LBA;

    if (cylinder != M_NULLPTR && head != M_NULLPTR && sector != M_NULLPTR)
    {
        const uint8_t* identifyPtr = M_REINTERPRET_CAST(const uint8_t*, &device->drive_info.IdentifyData.ata.Word000);
        uint32_t userAddressableCapacityCHS = M_BytesTo4ByteValue(identifyPtr[117], identifyPtr[116], identifyPtr[115],
                                                                  identifyPtr[114]); // CHS max sector capacity
        if (is_CHS_Mode_Supported(device))
        {
            if (is_Current_CHS_Info_Valid(device))
            {
                uint32_t headsPerCylinder = le16_to_host(device->drive_info.IdentifyData.ata.Word055);
                uint32_t sectorsPerTrack  = le16_to_host(device->drive_info.IdentifyData.ata.Word056);
                *cylinder                 = C_CAST(uint16_t, lba / C_CAST(uint32_t, headsPerCylinder* sectorsPerTrack));
                *head                     = C_CAST(uint8_t, (lba / sectorsPerTrack) % headsPerCylinder);
                *sector                   = C_CAST(uint8_t, (lba % sectorsPerTrack) + ATA_CHS_SECTOR_NUM_ADJUSTMENT);
                // check that this isn't above the value of words 58:57
                uint32_t currentSector =
                    C_CAST(uint32_t, (*cylinder)) * C_CAST(uint32_t, (*head)) * C_CAST(uint32_t, (*sector));
                if (currentSector > userAddressableCapacityCHS)
                {
                    // change the return value, but leave the calculated values as they are
                    ret = NOT_SUPPORTED;
                }
            }
            else
            {
                uint32_t headsPerCylinder = le16_to_host(device->drive_info.IdentifyData.ata.Word003);
                uint32_t sectorsPerTrack  = le16_to_host(device->drive_info.IdentifyData.ata.Word006);
                *cylinder                 = C_CAST(uint16_t, lba / C_CAST(uint32_t, headsPerCylinder* sectorsPerTrack));
                *head                     = C_CAST(uint8_t, (lba / sectorsPerTrack) % headsPerCylinder);
                *sector                   = C_CAST(uint8_t, (lba % sectorsPerTrack) + ATA_CHS_SECTOR_NUM_ADJUSTMENT);
                userAddressableCapacityCHS =
                    C_CAST(uint32_t, le16_to_host(device->drive_info.IdentifyData.ata.Word001)) *
                    C_CAST(uint32_t, le16_to_host(device->drive_info.IdentifyData.ata.Word003)) *
                    C_CAST(uint32_t, le16_to_host(device->drive_info.IdentifyData.ata.Word006));
                // check that this isn't above the value of words 58:57
                uint32_t currentSector =
                    C_CAST(uint32_t, (*cylinder)) * C_CAST(uint32_t, (*head)) * C_CAST(uint32_t, (*sector));
                if (currentSector > userAddressableCapacityCHS)
                {
                    // change the return value, but leave the calculated values as they are
                    ret = NOT_SUPPORTED;
                }
            }
        }
        else
        {
            ret = NOT_SUPPORTED;
        }
    }
    else
    {
        ret = BAD_PARAMETER;
    }

    return ret;
}

M_PARAM_RO(1)
M_PARAM_RO(2)
bool did_ATA_Command_Timeout(const tDevice* M_NONNULL device, const ataPassthroughCommand* M_NONNULL ataCommandOptions)
{
    bool     timedOut   = false;
    uint32_t timeoutSet = M_Max(ataCommandOptions->timeout, get_tDevice_Default_Command_Timeout(device));
    if ((get_tDevice_Last_Command_Completion_Time_NS(device) / UINT64_C(1000000000)) > timeoutSet)
    {

        timedOut = true;
    }
    return timedOut;
}
