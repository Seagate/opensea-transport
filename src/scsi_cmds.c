// SPDX-License-Identifier: MPL-2.0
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
// \file scsi_cmds.c   Implementation for SCSI command functions
//                     The intention of the file is to be generic & not OS specific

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

#include "common_public.h"
#include "platform_helper.h"
#include "scsi_helper_func.h"

// SCSI probe counter wrappers. Clamping keeps the uint8_t fields in passThroughHacks.scsiHacks
// overflow/underflow free; the attempt counters only feed the >= MAX_*_ATTEMPTS comparisons, so
// stopping them at those limits is the natural ceiling. Returning whether the value changed
// (rather than the new value) means a future version can hang hack-trigger decisions off the
// returned flag without changing these signatures.
M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_MP6_SP0_Success(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.mp6sp0Success < UINT8_MAX)
    {
        device->drive_info.passThroughHacks.scsiHacks.mp6sp0Success += 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_MP6_SP0_Success(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.mp6sp0Success > 0)
    {
        device->drive_info.passThroughHacks.scsiHacks.mp6sp0Success -= 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Attempted_MP6s(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.attemptedMP6s < MAX_MP6_ATTEMPTS)
    {
        device->drive_info.passThroughHacks.scsiHacks.attemptedMP6s += 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Attempted_MP6s(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.attemptedMP6s > 0)
    {
        device->drive_info.passThroughHacks.scsiHacks.attemptedMP6s -= 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Successful_MP6s(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.successfulMP6s < UINT8_MAX)
    {
        device->drive_info.passThroughHacks.scsiHacks.successfulMP6s += 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Successful_MP6s(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.successfulMP6s > 0)
    {
        device->drive_info.passThroughHacks.scsiHacks.successfulMP6s -= 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Attempted_MP10s(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.attemptedMP10s < MAX_MP10_ATTEMPTS)
    {
        device->drive_info.passThroughHacks.scsiHacks.attemptedMP10s += 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Attempted_MP10s(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.attemptedMP10s > 0)
    {
        device->drive_info.passThroughHacks.scsiHacks.attemptedMP10s -= 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Successful_MP10s(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.successfulMP10s < UINT8_MAX)
    {
        device->drive_info.passThroughHacks.scsiHacks.successfulMP10s += 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Successful_MP10s(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.successfulMP10s > 0)
    {
        device->drive_info.passThroughHacks.scsiHacks.successfulMP10s -= 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Attempted_LPs(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.attemptedLPs < MAX_LP_ATTEMPTS)
    {
        device->drive_info.passThroughHacks.scsiHacks.attemptedLPs += 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Attempted_LPs(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.attemptedLPs > 0)
    {
        device->drive_info.passThroughHacks.scsiHacks.attemptedLPs -= 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Successful_LPs(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.successfulLPs < UINT8_MAX)
    {
        device->drive_info.passThroughHacks.scsiHacks.successfulLPs += 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Successful_LPs(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.successfulLPs > 0)
    {
        device->drive_info.passThroughHacks.scsiHacks.successfulLPs -= 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Attempted_VPDs(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.attemptedVPDs < MAX_VPD_ATTEMPTS)
    {
        device->drive_info.passThroughHacks.scsiHacks.attemptedVPDs += 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Attempted_VPDs(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.attemptedVPDs > 0)
    {
        device->drive_info.passThroughHacks.scsiHacks.attemptedVPDs -= 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool increment_Hack_SCSI_Successful_VPDs(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.successfulVPDs < UINT8_MAX)
    {
        device->drive_info.passThroughHacks.scsiHacks.successfulVPDs += 1;
        return true;
    }
    return false;
}

M_PARAM_RW(1)
OPENSEA_TRANSPORT_API bool decrement_Hack_SCSI_Successful_VPDs(tDevice* M_NONNULL device)
{
    if (device->drive_info.passThroughHacks.scsiHacks.successfulVPDs > 0)
    {
        device->drive_info.passThroughHacks.scsiHacks.successfulVPDs -= 1;
        return true;
    }
    return false;
}

// NOTE: Flag and link are obsolete and should probably not be used.
//       NACA requires device support. Can be found in Inquiry
static M_INLINE uint8_t set_Control_Field(bool naca, bool flag, bool link)
{
    uint8_t controlField = UINT8_C(0);
    if (naca)
    {
        controlField |= BIT2;
    }
    if (flag)
    {
        controlField |= BIT1;
    }
    if (link)
    {
        controlField |= BIT0;
    }
    return controlField;
}

M_PARAM_RO(1)
static M_INLINE bool did_SCSI_Command_Timeout(const ScsiIoCtx* M_NONNULL scsiIoCtx)
{
    bool     timedOut     = false;
    uint32_t timeoutValue = M_Max(scsiIoCtx->timeout, get_tDevice_Default_Command_Timeout(scsiIoCtx->device));
    if ((get_tDevice_Last_Command_Completion_Time_NS(scsiIoCtx->device) / UINT64_C(1000000000)) > timeoutValue)
    {
        timedOut = true;
    }
    return timedOut;
}

// This is the private function so that it can be called by the ATA layer as well and make everything follow one single
// code path instead of multiple. This will enhance debug output since it will consistently be in one place for SCSI
// passthrough commands.
M_PARAM_RW(1)
M_PARAM_WO(2)
eReturnValues private_SCSI_Send_CDB(ScsiIoCtx* M_NONNULL scsiIoCtx, ptrSenseDataFields pSenseFields)
{
    eReturnValues      ret                       = UNKNOWN;
    bool               localSenseFieldsAllocated = false;
    ptrSenseDataFields localSenseFields          = M_NULLPTR;
    if (pSenseFields == M_NULLPTR)
    {
        localSenseFields = M_REINTERPRET_CAST(ptrSenseDataFields, safe_calloc(1, sizeof(senseDataFields)));
        if (!localSenseFields)
        {
            return MEMORY_FAILURE;
        }
        localSenseFieldsAllocated = true;
        pSenseFields              = localSenseFields;
    }
    // clear the last command sense data every single time before we issue any commands
    M_INITIALIZE_STRUCTURE(M_CONST_CAST(uint8_t*, scsiIoCtx->device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN);
    if (scsiIoCtx->psense != M_NULLPTR && scsiIoCtx->senseDataSize > 0 &&
        M_STATIC_CAST(uintptr_t, scsiIoCtx->psense) !=
            M_STATIC_CAST(uintptr_t, scsiIoCtx->device->drive_info.lastCommandSenseData))
    {
        // set sense data to zero to make sure there is no extra data left over in this buffer
        explicit_zeroes(M_CONST_CAST(uint8_t*, scsiIoCtx->psense), scsiIoCtx->senseDataSize);
    }
    print_tDevice_Verbose_String(scsiIoCtx->device, VERBOSITY_COMMAND_VERBOSE, "\n  CDB:\n");
    print_tDevice_Data_Buffer(scsiIoCtx->device, VERBOSITY_COMMAND_VERBOSE, scsiIoCtx->cdb, scsiIoCtx->cdbLength,
                              false);
#if defined(_DEBUG)
    // This is different for debug because sometimes we need to see if the data buffer actually changed after issuing a
    // command. This was very important for debugging windows issues, which is why I have this ifdef in place for debug
    // builds. - TJE
    if (scsiIoCtx->pdata != M_NULLPTR)
#else
    // Only print the data buffer being sent when it is a data transfer to the drive (data out command)
    if (scsiIoCtx->pdata != M_NULLPTR && scsiIoCtx->direction == XFER_DATA_OUT)
#endif
    {
        print_tDevice_Verbose_String(scsiIoCtx->device, VERBOSITY_BUFFERS, "\t  Data Buffer being sent:\n");
        print_tDevice_Data_Buffer(scsiIoCtx->device, VERBOSITY_BUFFERS, scsiIoCtx->pdata, scsiIoCtx->dataLength, true);
        print_tDevice_Verbose_String(scsiIoCtx->device, VERBOSITY_BUFFERS, "\n");
    }
    // send the command
    eReturnValues sendIOret = send_IO(scsiIoCtx);
    if (scsiIoCtx->psense)
    {
        print_tDevice_Verbose_String(scsiIoCtx->device, VERBOSITY_COMMAND_VERBOSE, "\n  Sense Data Buffer:\n");
        // The drive-declared sense length reports the total available data, not what fits in this caller's
        // buffer, so clamp it before dumping.
        uint32_t sensePrintLength =
            M_Min(get_Returned_Sense_Data_Length(scsiIoCtx->psense), scsiIoCtx->senseDataSize);
        print_tDevice_Data_Buffer(scsiIoCtx->device, VERBOSITY_COMMAND_VERBOSE, scsiIoCtx->psense,
                                  sensePrintLength, false);
        print_tDevice_Verbose_String(scsiIoCtx->device, VERBOSITY_COMMAND_VERBOSE, "\n");
    }

    copy_Last_Command_Sense_Data_To_tDevice(M_CONST_CAST(tDevice*, scsiIoCtx->device), scsiIoCtx->psense,
                                            M_Min(SPC3_SENSE_LEN, scsiIoCtx->senseDataSize));

    get_Sense_Data_Fields(scsiIoCtx->psense, scsiIoCtx->senseDataSize, pSenseFields);
    ret = check_Sense_Key_ASC_ASCQ_And_FRU(scsiIoCtx->device, pSenseFields->scsiStatusCodes.senseKey,
                                           pSenseFields->scsiStatusCodes.asc, pSenseFields->scsiStatusCodes.ascq,
                                           pSenseFields->scsiStatusCodes.fru);
    print_Sense_Fields_Verbose(scsiIoCtx->device, VERBOSITY_COMMAND_VERBOSE, pSenseFields);
    print_Command_Time_Verbose(scsiIoCtx->device, VERBOSITY_COMMAND_VERBOSE,
                               get_tDevice_Last_Command_Completion_Time_NS(scsiIoCtx->device));
#if defined(_DEBUG)
    // This is different for debug because sometimes we need to see if the data buffer actually changed after issuing a
    // command. This was very important for debugging windows issues, which is why I have this ifdef in place for debug
    // builds. - TJE
    if (scsiIoCtx->pdata != M_NULLPTR)
#else
    // Only print the data buffer being sent when it is a data transfer to the drive (data out command)
    if (scsiIoCtx->pdata != M_NULLPTR && scsiIoCtx->direction == XFER_DATA_IN)
#endif
    {
        print_tDevice_Verbose_String(scsiIoCtx->device, VERBOSITY_BUFFERS, "\t  Data Buffer being returned:\n");
        print_tDevice_Data_Buffer(scsiIoCtx->device, VERBOSITY_BUFFERS, scsiIoCtx->pdata, scsiIoCtx->dataLength, true);
        print_tDevice_Verbose_String(scsiIoCtx->device, VERBOSITY_BUFFERS, "\n");
    }
    if (ret == SUCCESS && sendIOret != SUCCESS)
    {
        ret = sendIOret;
    }

    if (did_SCSI_Command_Timeout(scsiIoCtx))
    {
        ret = OS_COMMAND_TIMEOUT;
    }

    // Send a test unit ready command if a problem was found to keep the device performing optimally
    if (scsiIoCtx->device->drive_info.passThroughHacks.testUnitReadyAfterAnyCommandFailure &&
        scsiIoCtx->device->drive_info.passThroughHacks.turfValue >= TURF_LIMIT &&
        scsiIoCtx->cdb[CDB_OPERATION_CODE] != TEST_UNIT_READY_CMD)
    {
        switch (ret)
        {
        case SUCCESS:
        case FAILURE:
        case OS_PASSTHROUGH_FAILURE:
        case OS_COMMAND_BLOCKED:
        case OS_COMMAND_NOT_AVAILABLE:
            break;
        default:
            // send a test unit ready
            // backup last sense data and time before we issue the TUR
            {
                uint64_t lastCommandTime = get_tDevice_Last_Command_Completion_Time_NS(scsiIoCtx->device);
                DECLARE_ZERO_INIT_ARRAY(uint8_t, lastSenseData, SPC3_SENSE_LEN);
                if (0 != safe_memcpy(lastSenseData, SIZE_OF_STACK_ARRAY(lastSenseData),
                                     scsiIoCtx->device->drive_info.lastCommandSenseData,
                                     sizeof(scsiIoCtx->device->drive_info.lastCommandSenseData)))
                    M_UNLIKELY
                    {
                        perror(
                            "Error backing up last sense data before TUR workaround. Final result may be truncated.");
                    }
                // issue test unit ready
                scsi_Test_Unit_Ready(scsiIoCtx->device, M_NULLPTR);
                // copy everything back now.
                set_tDevice_Last_Command_Completion_Time_NS(scsiIoCtx->device, lastCommandTime);
                if (0 != safe_memcpy(M_CONST_CAST(uint8_t*, scsiIoCtx->device->drive_info.lastCommandSenseData),
                                     sizeof(scsiIoCtx->device->drive_info.lastCommandSenseData), lastSenseData,
                                     SPC3_SENSE_LEN))
                    M_UNLIKELY
                    {
                        perror("Error restoring last sense data after TUR workaround. Final result may be truncated.");
                    }
            }
        }
    }

    if (localSenseFieldsAllocated)
    {
        safe_free_sensefields(&localSenseFields);
    }
    return ret;
}

// created this function as internal where we can add more flags for now so we can preserve previous functionality at
// this time. Did this so that write buffer can set the first and last segment flags for FWDL commands
M_PARAM_RO(1)
M_PARAM_RO(2)
M_PARAM_RW(4)
M_PARAM_WO(7)
M_NONNULL_IF_NONZERO_SIZE(4, 5)
M_NONNULL_IF_NONZERO_SIZE(7, 8)
static eReturnValues scsi_Send_Cdb_Int(const tDevice* M_NONNULL device,
                                       uint8_t* M_NONNULL       cdb,
                                       eCDBLen                  cdbLen,
                                       uint8_t* M_NULLABLE      pdata,
                                       uint32_t                 dataLen,
                                       eDataTransferDirection   dataDirection,
                                       uint8_t* M_NULLABLE      senseData,
                                       uint32_t                 senseDataLen,
                                       uint32_t                 timeoutSeconds,
                                       bool                     fwdlFirstSegment,
                                       bool                     fwdlLastSegment)
{
    eReturnValues ret = UNKNOWN;
    ScsiIoCtx     scsiIoCtx;
    uint8_t*      senseBuffer    = senseData;
    uint32_t      senseBufferLen = senseDataLen;
    M_INITIALIZE_STRUCTURE(&scsiIoCtx, sizeof(ScsiIoCtx));

    if (senseData == M_NULLPTR || senseDataLen == UINT32_C(0))
    {
        senseBuffer    = M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData);
        senseBufferLen = SPC3_SENSE_LEN;
    }
    else
    {
        explicit_zeroes(senseBuffer, senseDataLen);
    }
    // check a couple of the parameters before continuing
    if (device == M_NULLPTR)
    {
        perror("device struct is M_NULLPTR!");
        return BAD_PARAMETER;
    }
    if (cdb == M_NULLPTR)
    {
        perror("cdb array is M_NULLPTR!");
        return BAD_PARAMETER;
    }
    if (cdbLen == CDB_LEN_UNKNOWN)
    {
        perror("Invalid CDB length specified!");
        return BAD_PARAMETER;
    }
    if (pdata == M_NULLPTR && dataLen != UINT32_C(0))
    {
        perror("Datalen must be set to 0 when pdata is M_NULLPTR");
        return BAD_PARAMETER;
    }

    // set up the context
    scsiIoCtx.device        = M_CONST_CAST(tDevice*, device);
    scsiIoCtx.psense        = senseBuffer;
    scsiIoCtx.senseDataSize = senseBufferLen;
    if (0 != safe_memcpy(&scsiIoCtx.cdb[CDB_OPERATION_CODE], SCSI_IO_CTX_MAX_CDB_LEN, &cdb[CDB_OPERATION_CODE],
                         C_CAST(size_t, cdbLen))) // this cast to size_t should be safe since cdbLen should never be
                                                  // negative and should match a common value in the enum-TJE
    {
        perror("Error copying CDB data");
        return BAD_PARAMETER;
    }
    scsiIoCtx.cdbLength        = C_CAST(uint8_t, cdbLen);
    scsiIoCtx.direction        = dataDirection;
    scsiIoCtx.pdata            = pdata;
    scsiIoCtx.dataLength       = dataLen;
    scsiIoCtx.verbose          = 0;
    scsiIoCtx.timeout          = M_Max(timeoutSeconds, get_tDevice_Default_Command_Timeout(device));
    scsiIoCtx.fwdlFirstSegment = fwdlFirstSegment;
    scsiIoCtx.fwdlLastSegment  = fwdlLastSegment;
    if (timeoutSeconds == 0)
    {
        scsiIoCtx.timeout = M_Max(DEFAULT_COMMAND_TIMEOUT, get_tDevice_Default_Command_Timeout(device));
    }

    ret = private_SCSI_Send_CDB(&scsiIoCtx, M_NULLPTR);

    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Send_Cdb(const tDevice* M_NONNULL device,
                                                  uint8_t* M_NONNULL       cdb,
                                                  eCDBLen                  cdbLen,
                                                  uint8_t* M_NULLABLE      pdata,
                                                  uint32_t                 dataLen,
                                                  eDataTransferDirection   dataDirection,
                                                  uint8_t* M_NULLABLE      senseData,
                                                  uint32_t                 senseDataLen,
                                                  uint32_t                 timeoutSeconds)
{
    return scsi_Send_Cdb_Int(device, cdb, cdbLen, pdata, dataLen, dataDirection, senseData, senseDataLen,
                             timeoutSeconds, false, false);
}

M_PARAM_WO(6)
OPENSEA_TRANSPORT_API eReturnValues scsi_SecurityProtocol_In(const tDevice* M_NONNULL device,
                                                             uint8_t                  securityProtocol,
                                                             uint16_t                 securityProtocolSpecific,
                                                             bool                     inc512,
                                                             uint32_t                 allocationLength,
                                                             uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);
    uint32_t dataLength = allocationLength;

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Security Protocol In\n");

    cdb[CDB_OPERATION_CODE] = SECURITY_PROTOCOL_IN;
    cdb[CDB_1]              = securityProtocol;
    cdb[CDB_2]              = M_Byte1(securityProtocolSpecific);
    cdb[CDB_3]              = M_Byte0(securityProtocolSpecific);
    if (inc512)
    {
        cdb[CDB_4] |= BIT7;
        dataLength *= LEGACY_DRIVE_SEC_SIZE;
    }
    cdb[CDB_5]         = RESERVED;
    cdb[CDB_6]         = M_Byte3(allocationLength);
    cdb[CDB_7]         = M_Byte2(allocationLength);
    cdb[CDB_8]         = M_Byte1(allocationLength);
    cdb[CDB_9]         = M_Byte0(allocationLength);
    cdb[CDB_10]        = RESERVED;
    cdb[CDB12_CONTROL] = set_Control_Field(false, false, false);

    if (ptrData && allocationLength)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Security Protocol In", ret);
    return ret;
}

M_PARAM_RW(1)
static void set_report_supported_op_codes_hacks(tDevice* M_NONNULL device, bool rctd, uint8_t reportingOptions)
{
    senseDataFields senseFields;
    M_INITIALIZE_STRUCTURE(&senseFields, sizeof(senseDataFields));
    get_Sense_Data_Fields(M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                          &senseFields);
    if (senseFields.validStructure)
    {
        // if invalid operation code, set hack that this is not supported. Do not block this command in this
        // function, just set that so upper layers can choose what to do.
        if (senseFields.scsiStatusCodes.senseKey == SENSE_KEY_ILLEGAL_REQUEST &&
            senseFields.scsiStatusCodes.asc == 0x20 && senseFields.scsiStatusCodes.ascq == 0x00)
        {
            set_Hack_SCSI_No_Report_Supported_Ops(device, true, PH_BY_PROBE);
        }
        else if (senseFields.scsiStatusCodes.senseKey == SENSE_KEY_ILLEGAL_REQUEST &&
                 senseFields.scsiStatusCodes.asc == 0x24 && senseFields.scsiStatusCodes.ascq == 0x00)
        {
            // If invalid field in CDB, check the field pointer (if available) and see if it doesn't like the report
            // type if the field pointer is not available, assume it does not support the report type...-not great,
            // but will probably work well enough for translated devices.
            if (senseFields.senseKeySpecificInformation.senseKeySpecificValid &&
                senseFields.senseKeySpecificInformation.type == SENSE_KEY_SPECIFIC_FIELD_POINTER)
            {
                if (senseFields.senseKeySpecificInformation.field.cdbOrData &&
                    senseFields.senseKeySpecificInformation.field.fieldPointer == 2)
                {
                    if ((senseFields.senseKeySpecificInformation.field.bitPointerValid &&
                         senseFields.senseKeySpecificInformation.field.bitPointer == 2) ||
                        !rctd)
                    {
                        // reporting options is not liked.
                        if (reportingOptions == REPORT_ALL)
                        {
                            set_Hack_SCSI_Report_All_Op_Codes(device, false, PH_BY_PROBE);
                        }
                        else // assume all other report types are not supported for single operation codes being
                             // requested.
                        {
                            set_Hack_SCSI_Report_Single_Op_Codes(device, false, PH_BY_PROBE);
                        }
                    }
                }
            }
            else
            {
                // assuming report type was not liked...should mostly be translators here. Native SCSI devices
                // should give the field pointer.
                if (reportingOptions == REPORT_ALL)
                {
                    set_Hack_SCSI_Report_All_Op_Codes(device, false, PH_BY_PROBE);
                }
                else // assume all other report types are not supported for single operation codes being requested.
                {
                    set_Hack_SCSI_Report_Single_Op_Codes(device, false, PH_BY_PROBE);
                }
            }
        }
    }
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Report_Supported_Operation_Codes(const tDevice* M_NONNULL device,
                                                                          bool                     rctd,
                                                                          uint8_t                  reportingOptions,
                                                                          uint8_t             requestedOperationCode,
                                                                          uint16_t            reequestedServiceAction,
                                                                          uint32_t            allocationLength,
                                                                          uint8_t* M_NULLABLE ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Requesting SCSI Supported Op Codes\n");

    cdb[CDB_OPERATION_CODE] = REPORT_SUPPORTED_OPERATION_CODES_CMD;
    cdb[CDB_1]              = 0x0C; // This is always 0x0C per SPC spec
    if (rctd)
    {
        cdb[CDB_2] |= BIT7;
    }
    cdb[CDB_2] |= C_CAST(uint8_t, reportingOptions& UINT8_C(0x07)); // bit 0,1,2 only valid
    cdb[CDB_3]         = requestedOperationCode;
    cdb[CDB_4]         = M_Byte1(reequestedServiceAction);
    cdb[CDB_5]         = M_Byte0(reequestedServiceAction);
    cdb[CDB_6]         = M_Byte3(allocationLength);
    cdb[CDB_7]         = M_Byte2(allocationLength);
    cdb[CDB_8]         = M_Byte1(allocationLength);
    cdb[CDB_9]         = M_Byte0(allocationLength);
    cdb[CDB_10]        = RESERVED;
    cdb[CDB12_CONTROL] = set_Control_Field(false, false, false);

    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Supported Op Codes", ret);
    if (ret != SUCCESS)
    {
        set_report_supported_op_codes_hacks(M_CONST_CAST(tDevice*, device), rctd, reportingOptions);
    }
    return ret;
}

M_PARAM_RO(1)
M_PARAM_RW(2)
static eSCSICmdSupport is_SCSI_Operation_Code_Supported_InqDT(const tDevice* M_NONNULL                  device,
                                                              ptrScsiOperationCodeInfoRequest M_NONNULL request)
{
    eSCSICmdSupport cmdsupport = SCSI_CMD_SUPPORT_UNKNOWN;
    if (request->serviceActionValid == false || request->operationCode == WRITE_BUFFER_CMD)
    {
        // Use cmdDT
        uint8_t* inqDT = M_REINTERPRET_CAST(
            uint8_t*, safe_calloc_aligned(UINT8_MAX, sizeof(uint8_t), get_Device_IO_Minimum_Alignment(device)));
        if (inqDT != M_NULLPTR)
        {
            if (SUCCESS == scsi_Inquiry(device, inqDT, UINT8_MAX, request->operationCode, false, true))
            {
                // Check the support field for return code and copy back CDB usage data
                // Set return code. The enum is setup to exactly match the values in the support field
                cmdsupport                  = M_STATIC_CAST(eSCSICmdSupport, get_bit_range_uint8(inqDT[1], 2, 0));
                request->cdbUsageDataLength = inqDT[5];
                if (0 != safe_memcpy(request->cdbUsageData, CDB_LEN_MAX, &inqDT[6], M_Min(UINT8_MAX - 6, inqDT[5])))
                {
                    perror("Error copying CDB usage data");
                    safe_free_aligned(&inqDT);
                    return SCSI_CMD_SUPPORT_UNKNOWN;
                }
                if (request->serviceAction != UINT16_C(0))
                {
                    request->requestRetriedWithoutSA = true;
                }
            }
            else
            {
                // This should not happen, but assume not supported in case this is a firmware error
                cmdsupport = SCSI_CMD_SUPPORT_NOT_SUPPORTED;
            }
            safe_free_aligned(&inqDT);
        }
        else
        {
            cmdsupport = SCSI_CMD_SUPPORT_UNKNOWN_RETRY;
        }
    }
    else
    {
        // We cannot determine if this command is valid with a service action using cmddt
        cmdsupport = SCSI_CMD_SUPPORT_UNKNOWN;
    }
    return cmdsupport;
}

M_PARAM_RO(1)
M_PARAM_RW(2)
static eSCSICmdSupport is_SCSI_Operation_Code_Supported_ReportOP(const tDevice* M_NONNULL                  device,
                                                                 ptrScsiOperationCodeInfoRequest M_NONNULL request)
{
    eSCSICmdSupport cmdsupport    = SCSI_CMD_SUPPORT_UNKNOWN;
    uint32_t        requestOpSize = CDB_LEN_MAX + UINT32_C(4);
    uint8_t*        requestOpCode = M_REINTERPRET_CAST(
        uint8_t*, safe_calloc_aligned(requestOpSize, sizeof(uint8_t), get_Device_IO_Minimum_Alignment(device)));
    if (requestOpCode != M_NULLPTR)
    {
// use report supported operation codes to check this CDB
// TODO: Handle write buffer special case. Behavior changes based on standard it complies to
#define MAX_OPCODE_RETRY UINT8_C(2)
        uint8_t retrycount      = UINT8_C(0);
        bool    requestComplete = false;
        do
        {
            if (request->serviceActionValid)
            {
                // request with service action
                if (SUCCESS == scsi_Report_Supported_Operation_Codes(
                                   device, false, REPORT_OPERATION_CODE_AND_SERVICE_ACTION, request->operationCode,
                                   request->serviceAction, requestOpSize, requestOpCode))
                {
                    requestComplete = true;
                    break;
                }
                else
                {
                    // Invalid field in CDB can occur if a service action is associated with this command.
                    // Retry with service action disabled ONLY if it is zero
                    if (request->serviceAction == UINT16_C(0) || request->operationCode == WRITE_BUFFER_CMD)
                    {
                        request->serviceActionValid      = false;
                        request->requestRetriedWithoutSA = true;
                    }
                    else
                    {
                        // do not retry
                        break;
                    }
                }
            }
            else
            {
                // request without a service action
                if (SUCCESS == scsi_Report_Supported_Operation_Codes(device, false, REPORT_OPERATION_CODE,
                                                                     request->operationCode, UINT16_C(0), requestOpSize,
                                                                     requestOpCode))
                {
                    requestComplete = true;
                    break;
                }
                else
                {
                    // Invalid field in CDB can occur if a service action is associated with this command.
                    request->serviceActionValid = true;
                }
            }
            ++retrycount;
        } while (!requestComplete && retrycount < MAX_OPCODE_RETRY);
        if (requestComplete)
        {
            cmdsupport                    = M_STATIC_CAST(eSCSICmdSupport, get_bit_range_uint8(requestOpCode[1], 2, 0));
            request->multipleLogicalUnits = get_bit_range_uint8(requestOpCode[1], 6, 5);
            request->cdbUsageDataLength   = bytes_To_Uint16(requestOpCode[2], requestOpCode[3]);
            if (0 != safe_memcpy(request->cdbUsageData, CDB_LEN_MAX, &requestOpCode[4],
                                 M_Min(request->cdbUsageDataLength, CDB_LEN_MAX)))
            {
                perror("Error copying CDB usage data");
                safe_free_aligned(&requestOpCode);
                return SCSI_CMD_SUPPORT_UNKNOWN;
            }
        }
        safe_free_aligned(&requestOpCode);
    }
    else
    {
        cmdsupport = SCSI_CMD_SUPPORT_UNKNOWN_RETRY;
    }
    return cmdsupport;
}

M_PARAM_RW(1)
static bool check_inq_cmddt(tDevice* M_NONNULL device)
{
    bool     cmddtSupported = false;
    uint8_t* inqDT =
        M_REINTERPRET_CAST(uint8_t*, safe_calloc_aligned(18, sizeof(uint8_t), get_Device_IO_Minimum_Alignment(device)));
    if (inqDT != M_NULLPTR)
    {
        if (SUCCESS == scsi_Inquiry(device, inqDT, UINT32_C(18), INQUIRY_CMD, false, true))
        {
            // While it is a good idea to check the data response, it is also not necessary.
            // Inquiry is a required command and if CMD DT is not supported a check condition with invalid field
            // in CDB is provided as the response so getting a good response means this is supported. - TJE
            set_Hack_SCSI_CmdDT_Checked(device, true, PH_BY_PROBE);
            set_Hack_SCSI_CmdDT_Supported(device, true, PH_BY_PROBE);
            cmddtSupported                                               = true;
        }
        else
        {
            // if this is rejected, consider this checked and not supported
            set_Hack_SCSI_CmdDT_Checked(device, true, PH_BY_PROBE);
            set_Hack_SCSI_CmdDT_Supported(device, false, PH_BY_PROBE);
        }
        safe_free_aligned(&inqDT);
    }
    return cmddtSupported;
}

OPENSEA_TRANSPORT_API eSCSICmdSupport is_SCSI_Operation_Code_Supported(const tDevice* M_NONNULL        device,
                                                                       ptrScsiOperationCodeInfoRequest request)
{
    eSCSICmdSupport cmdsupport = SCSI_CMD_SUPPORT_UNKNOWN;
    // Special cases to handle:
    //  Write buffer (firmware download) - may be reported in different ways depending on drive/standard. Sometimes
    //  service action applies, sometimes it doesn't

    if (device != M_NULLPTR && request != M_NULLPTR)
    {
        bool checkCmd = true;
        if (device->drive_info.passThroughHacks.scsiHacks.noReportSupportedOperations &&
            (device->drive_info.passThroughHacks.scsiHacks.cmdDTchecked &&
             !device->drive_info.passThroughHacks.scsiHacks.cmdDTSupported))
        {
            // Cannot do anything to check for this command
            cmdsupport = SCSI_CMD_SUPPORT_UNKNOWN;
            checkCmd   = false;
        }
        else if (!device->drive_info.passThroughHacks.scsiHacks.cmdDTchecked)
        {
            // only check cmddt if less than SPC-3
            // try a CMD DT request for the inquiry command to see if it passes or not to figure out if this method is
            // supported
            if (device->drive_info.scsiVersion < SCSI_VERSION_SPC_3 && !check_inq_cmddt(M_CONST_CAST(tDevice*, device)))
            {
                cmdsupport = SCSI_CMD_SUPPORT_UNKNOWN_RETRY;
                checkCmd   = false;
            }
        }
        if (checkCmd)
        {
            request->requestRetriedWithoutSA = false;
            request->multipleLogicalUnits    = 0;
            if (device->drive_info.scsiVersion >= SCSI_VERSION_SPC_3 &&
                !device->drive_info.passThroughHacks.scsiHacks.noReportSupportedOperations)
            {
                cmdsupport = is_SCSI_Operation_Code_Supported_ReportOP(device, request);
            }
            else
            {
                cmdsupport = is_SCSI_Operation_Code_Supported_InqDT(device, request);
            }
        }
    }

    return cmdsupport;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Sanitize_Cmd(const tDevice* M_NONNULL device,
                                                      eScsiSanitizeFeature     sanitizeFeature,
                                                      bool                     immediate,
                                                      bool                     znr,
                                                      bool                     ause,
                                                      uint16_t                 parameterListLength,
                                                      uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);
    eDataTransferDirection dataDir = XFER_NO_DATA;

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Sanitize Command\n");

    cdb[CDB_OPERATION_CODE] = SANITIZE_CMD;
    cdb[CDB_1]              = sanitizeFeature & 0x1F; // make sure we don't set any higher bits
    if (immediate)
    {
        cdb[CDB_1] |= BIT7;
    }
    if (znr)
    {
        cdb[CDB_1] |= BIT6;
    }
    if (ause)
    {
        cdb[CDB_1] |= BIT5;
    }
    cdb[CDB_2] = RESERVED;
    cdb[CDB_3] = RESERVED;
    cdb[CDB_4] = RESERVED;
    cdb[CDB_5] = RESERVED;
    cdb[CDB_6] = RESERVED;
    // parameter list length
    cdb[CDB_7]         = M_Byte1(parameterListLength);
    cdb[CDB_8]         = M_Byte0(parameterListLength);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    switch (sanitizeFeature)
    {
    case SCSI_SANITIZE_OVERWRITE:
        dataDir = XFER_DATA_OUT;
        break;
    default:
        dataDir = XFER_NO_DATA;
        break;
    }

    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, parameterListLength,
                        dataDir, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Sanitize", ret);
    return ret;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Sanitize_Block_Erase(const tDevice* M_NONNULL device,
                                                              bool                     allowUnrestrictedSanitizeExit,
                                                              bool                     immediate,
                                                              bool                     znr)
{
    return scsi_Sanitize_Cmd(device, SCSI_SANITIZE_BLOCK_ERASE, immediate, znr, allowUnrestrictedSanitizeExit, 0,
                             M_NULLPTR);
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Sanitize_Cryptographic_Erase(const tDevice* M_NONNULL device,
                                                                      bool allowUnrestrictedSanitizeExit,
                                                                      bool immediate,
                                                                      bool znr)
{
    return scsi_Sanitize_Cmd(device, SCSI_SANITIZE_CRYPTOGRAPHIC_ERASE, immediate, znr, allowUnrestrictedSanitizeExit,
                             0, M_NULLPTR);
}

M_PARAM_RO(1) OPENSEA_TRANSPORT_API eReturnValues scsi_Sanitize_Exit_Failure_Mode(const tDevice* M_NONNULL device)
{
    return scsi_Sanitize_Cmd(device, SCSI_SANITIZE_EXIT_FAILURE_MODE, false, false, false, 0, M_NULLPTR);
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Sanitize_Overwrite(const tDevice* M_NONNULL   device,
                                                            bool                       allowUnrestrictedSanitizeExit,
                                                            bool                       znr,
                                                            bool                       immediate,
                                                            bool                       invertBetweenPasses,
                                                            eScsiSanitizeOverwriteTest test,
                                                            uint8_t                    overwritePasses,
                                                            uint8_t* M_NULLABLE        pattern,
                                                            uint16_t                   patternLengthBytes)
{
    eReturnValues ret = UNKNOWN;
    if ((patternLengthBytes != 0 && pattern == M_NULLPTR) || (patternLengthBytes > get_Device_BlockSize(device)))
    {
        return BAD_PARAMETER;
    }
    uint8_t* overwriteBuffer =
        safe_calloc_aligned(patternLengthBytes + 4, sizeof(uint8_t), get_Device_IO_Minimum_Alignment(device));
    if (!overwriteBuffer)
    {
        return MEMORY_FAILURE;
    }
    overwriteBuffer[0] = overwritePasses & UINT8_C(0x1F);
    overwriteBuffer[0] |= C_CAST(uint8_t, (C_CAST(uint8_t, test) & UINT8_C(0x03)) << 5);
    if (invertBetweenPasses)
    {
        overwriteBuffer[0] |= BIT7;
    }
    overwriteBuffer[1] = RESERVED;
    overwriteBuffer[2] = M_Byte1(patternLengthBytes);
    overwriteBuffer[3] = M_Byte0(patternLengthBytes);
    if (patternLengthBytes > 0)
    {
        if (0 != safe_memcpy(&overwriteBuffer[4], patternLengthBytes, pattern, patternLengthBytes))
        {
            perror("Error copying SCSI Sanitize Overwrite pattern data data buffer");
            safe_free_aligned(&overwriteBuffer);
            return MEMORY_FAILURE;
        }
    }
    ret = scsi_Sanitize_Cmd(device, SCSI_SANITIZE_OVERWRITE, immediate, znr, allowUnrestrictedSanitizeExit,
                            patternLengthBytes + 4, overwriteBuffer);
    safe_free_aligned(&overwriteBuffer);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Request_Sense_Cmd(const tDevice* M_NONNULL device,
                                                           bool                     descriptorBit,
                                                           uint8_t* M_NONNULL       pdata,
                                                           uint16_t                 dataSize)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Request Sense Command\n");

    if (pdata == M_NULLPTR)
    {
        return BAD_PARAMETER;
    }

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = REQUEST_SENSE_CMD; // REQUEST_SENSE;
    if (descriptorBit)
    {
        cdb[CDB_1] |= SCSI_REQUEST_SENSE_DESC_BIT_SET;
    }
    if (dataSize > SPC3_SENSE_LEN)
    {
        cdb[CDB_4] = SPC3_SENSE_LEN;
    }
    else
    {
        cdb[CDB_4] = M_Byte0(dataSize);
    }
    cdb[CDB6_CONTROL] = set_Control_Field(false, false, false);

    explicit_zeroes(pdata, dataSize);
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), pdata, dataSize, XFER_DATA_IN,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Request Sense", ret);
    return ret;
}

M_PARAM_RW(1)
static void set_log_sense_hacks(tDevice* M_NONNULL device, uint8_t pageCode, uint8_t subpageCode)
{
    senseDataFields senseFields;
    M_INITIALIZE_STRUCTURE(&senseFields, sizeof(senseDataFields));
    get_Sense_Data_Fields(M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                          &senseFields);
    if (senseFields.validStructure)
    {
        // if invalid operation code, set hack that this is not supported. Do not block this command in this
        // function, just set that so upper layers can choose what to do.
        if (senseFields.scsiStatusCodes.senseKey == SENSE_KEY_ILLEGAL_REQUEST &&
            senseFields.scsiStatusCodes.asc == 0x20 && senseFields.scsiStatusCodes.ascq == 0x00)
        {
            set_Hack_SCSI_No_Log_Pages(device, true, PH_BY_PROBE);
        }
        else if (senseFields.scsiStatusCodes.senseKey == SENSE_KEY_ILLEGAL_REQUEST &&
                 senseFields.scsiStatusCodes.asc == 0x24 && senseFields.scsiStatusCodes.ascq == 0x00)
        {
            // If invalid field in CDB, check the field pointer (if available) and see if it doesn't like the report
            // type if the field pointer is not available, assume it does not support the report type...-not great,
            // but will probably work well enough for translated devices.
            if (senseFields.senseKeySpecificInformation.senseKeySpecificValid &&
                senseFields.senseKeySpecificInformation.type == SENSE_KEY_SPECIFIC_FIELD_POINTER)
            {
                if (senseFields.senseKeySpecificInformation.field.cdbOrData &&
                    senseFields.senseKeySpecificInformation.field.fieldPointer == 3)
                {
                    set_Hack_SCSI_No_Log_Sub_Pages(device, true, PH_BY_PROBE);
                }
            }
            else
            {
                // no sense key specific information, so we need to check a few other things to decide when this is
                // not supported.
                increment_Hack_SCSI_Attempted_LPs(device);
                // only come into here if we have not previously read a log page page successfully.
                if (device->drive_info.passThroughHacks.scsiHacks.successfulLPs == 0)
                {
                    if (pageCode == 0 && subpageCode == 0xFF)
                    {
                        // since list of page and subpages supported returned an error, assume subpages are not
                        // supported.
                        set_Hack_SCSI_No_Log_Sub_Pages(device, true, PH_BY_PROBE);
                    }
                    else if ((pageCode == 0 && subpageCode == 0) ||
                             (device->drive_info.passThroughHacks.scsiHacks.attemptedLPs >= MAX_LP_ATTEMPTS))
                    {
                        // assume that since the list of supported pages was requested that this device does not
                        // support log pages at all. This is a reasonable assumption to make and should help with
                        // USB drives
                        // we've attempted at least MAX_LP_ATTEMPTS to read a log page page and it has not been
                        // successful, so assume this device does not support log pages.
                        set_Hack_SCSI_No_Log_Pages(device, true, PH_BY_PROBE);
                    }
                }
            }
        }
    }
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Log_Sense_Cmd(const tDevice* M_NONNULL device,
                                                       bool                     saveParameters,
                                                       uint8_t                  pageControl,
                                                       uint8_t                  pageCode,
                                                       uint8_t                  subpageCode,
                                                       uint16_t                 paramPointer,
                                                       uint8_t* M_NULLABLE      ptrData,
                                                       uint16_t                 dataSize)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                           "Sending SCSI Log Sense Command, page code: 0x%02" PRIx8 "\n", pageCode);
    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = LOG_SENSE_CMD;
    if (saveParameters)
    {
        cdb[CDB_1] |= 0x01;
    }
    cdb[CDB_2] |= C_CAST(uint8_t, (pageControl & UINT8_C(0x03)) << 6);
    cdb[CDB_2] |= C_CAST(uint8_t, pageCode& UINT8_C(0x3F));
    cdb[CDB_3]         = subpageCode;
    cdb[CDB_4]         = RESERVED;
    cdb[CDB_5]         = M_Byte1(paramPointer);
    cdb[CDB_6]         = M_Byte0(paramPointer);
    cdb[CDB_7]         = M_Byte1(dataSize);
    cdb[CDB_8]         = M_Byte0(dataSize);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    if (dataSize > 0)
    {
        explicit_zeroes(ptrData, dataSize);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize, XFER_DATA_IN,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Log Sense", ret);
    if (ret != SUCCESS)
    {
        set_log_sense_hacks(M_CONST_CAST(tDevice*, device), pageCode, subpageCode);
    }
    else if (ret == SUCCESS)
    {
        increment_Hack_SCSI_Successful_LPs(M_CONST_CAST(tDevice*, device));
    }
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Log_Select_Cmd(const tDevice* M_NONNULL device,
                                                        bool                     pcr,
                                                        bool                     sp,
                                                        uint8_t                  pageControl,
                                                        uint8_t                  pageCode,
                                                        uint8_t                  subpageCode,
                                                        uint16_t                 parameterListLength,
                                                        uint8_t* M_NULLABLE      ptrData,
                                                        uint32_t                 dataSize)
{
    eReturnValues ret = UNKNOWN;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                           "Sending SCSI Log Select Command, page code 0x%02" PRIx8 "\n", pageCode);

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = LOG_SELECT_CMD;
    if (sp)
    {
        cdb[CDB_1] |= UINT8_C(0x01);
    }
    if (pcr)
    {
        cdb[CDB_1] |= BIT1;
    }
    cdb[CDB_2] |= C_CAST(uint8_t, (pageControl & UINT8_C(0x03)) << 6);
    cdb[CDB_2] |= C_CAST(uint8_t, pageCode& UINT8_C(0x3F));
    cdb[CDB_3]         = subpageCode;
    cdb[CDB_4]         = RESERVED;
    cdb[CDB_5]         = RESERVED;
    cdb[CDB_6]         = RESERVED;
    cdb[CDB_7]         = M_Byte1(parameterListLength);
    cdb[CDB_8]         = M_Byte0(parameterListLength);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);
    // send the command
    if (parameterListLength > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Log Select", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Send_Diagnostic(const tDevice* M_NONNULL device,
                                                         uint8_t                  selfTestCode,
                                                         uint8_t                  pageFormat,
                                                         uint8_t                  selfTestBit,
                                                         uint8_t                  deviceOffLIne,
                                                         uint8_t                  unitOffLine,
                                                         uint16_t                 parameterListLength,
                                                         uint8_t* M_NULLABLE      pdata,
                                                         uint16_t                 dataSize,
                                                         uint32_t                 timeoutSeconds)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);
    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Send Diagnostic Command\n");
    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = SEND_DIAGNOSTIC_CMD; // Send Diagnostic
    cdb[CDB_1] |= C_CAST(uint8_t, selfTestCode << 5);
    cdb[CDB_1] |= C_CAST(uint8_t, (pageFormat & UINT8_C(0x01)) << 4);
    cdb[CDB_1] |= C_CAST(uint8_t, (selfTestBit & UINT8_C(0x01)) << 2);
    cdb[CDB_1] |= C_CAST(uint8_t, (deviceOffLIne & UINT8_C(0x01)) << 1);
    cdb[CDB_1] |= C_CAST(uint8_t, (unitOffLine & UINT8_C(0x01)));
    cdb[CDB_3]        = M_Byte1(parameterListLength);
    cdb[CDB_4]        = M_Byte0(parameterListLength);
    cdb[CDB6_CONTROL] = set_Control_Field(false, false, false);
    // send the command
    if (!pdata)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            timeoutSeconds);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), pdata, dataSize, XFER_DATA_OUT,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            timeoutSeconds);
    }
    print_tDevice_Return_Enum(device, "Send Diagnostic", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_Capacity_10(const tDevice* M_NONNULL device,
                                                          uint8_t* M_NULLABLE      pdata,
                                                          uint16_t                 dataSize)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read Capacity 10 command\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = READ_CAPACITY_10;
    // obsolete fields are not currently set related to relative addressing. - TJE
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);
    // send the command
    if (dataSize > 0 && pdata)
    {
        explicit_zeroes(pdata, dataSize);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), pdata, dataSize, XFER_DATA_IN,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read Capacity 10", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_Capacity_16(const tDevice* M_NONNULL device,
                                                          uint8_t* M_NULLABLE      pdata,
                                                          uint32_t                 dataSize)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read Capacity 16 command\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = READ_CAPACITY_16;
    cdb[CDB_1]              = 0x10;
    cdb[CDB_2]              = RESERVED;
    cdb[CDB_3]              = RESERVED;
    cdb[CDB_4]              = RESERVED;
    cdb[CDB_5]              = RESERVED;
    cdb[CDB_6]              = RESERVED;
    cdb[CDB_7]              = RESERVED;
    cdb[CDB_8]              = RESERVED;
    cdb[CDB_9]              = RESERVED;
    cdb[CDB_10]             = M_Byte3(dataSize);
    cdb[CDB_11]             = M_Byte2(dataSize);
    cdb[CDB_12]             = M_Byte1(dataSize);
    cdb[CDB_13]             = M_Byte0(dataSize);
    cdb[CDB_14]             = RESERVED;
    cdb[CDB16_CONTROL]      = 0;
    // send the command
    if (dataSize > 0)
    {
        explicit_zeroes(pdata, dataSize);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), pdata, dataSize, XFER_DATA_IN,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read Capacity 16", ret);
    return ret;
}

M_PARAM_RW(1)
static void set_mode_sense_hacks(tDevice* M_NONNULL    device,
                                 M_ATTR_UNUSED uint8_t pageCode,
                                 uint8_t               subpageCode,
                                 bool                  tenByte)
{
    senseDataFields senseFields;
    M_INITIALIZE_STRUCTURE(&senseFields, sizeof(senseDataFields));
    get_Sense_Data_Fields(M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                          &senseFields);
    if (senseFields.validStructure)
    {
        // if invalid operation code, set hack that this is not supported. Do not block this command in this
        // function, just set that so upper layers can choose what to do.
        if (senseFields.scsiStatusCodes.senseKey == SENSE_KEY_ILLEGAL_REQUEST &&
            senseFields.scsiStatusCodes.asc == 0x20 && senseFields.scsiStatusCodes.ascq == 0x00)
        {
            // This is only accurate for drives that ONLY support the mode sense/select 6 byte commands.
            // May need to expand this condition further to make sure it does not cause more impact.
            // by default, almost all opensea-operations code uses the 10 byte command instead for modern drives.
            // This is expected to have little to no impact on modern devices - TJE
            if (tenByte)
            {
                if (device->drive_info.passThroughHacks.scsiHacks.successfulMP10s == 0)
                {
                    set_Hack_SCSI_Mode6_Bytes(device, true, PH_BY_PROBE);
                }
            }
            else
            {
                if (device->drive_info.passThroughHacks.scsiHacks.successfulMP6s == 0 &&
                    device->drive_info.passThroughHacks.scsiHacks.attemptedMP6s >= MAX_MP6_ATTEMPTS)
                {
                    set_Hack_SCSI_No_Mode_Pages(device, true, PH_BY_PROBE);
                }
            }
        }
        else if (senseFields.scsiStatusCodes.senseKey == SENSE_KEY_ILLEGAL_REQUEST &&
                 senseFields.scsiStatusCodes.asc == 0x24 && senseFields.scsiStatusCodes.ascq == 0x00)
        {
            // If invalid field in CDB, check the field pointer (if available) and see if it doesn't like the report
            // type if the field pointer is not available, assume it does not support the report type...-not great,
            // but will probably work well enough for translated devices.
            if (senseFields.senseKeySpecificInformation.senseKeySpecificValid &&
                senseFields.senseKeySpecificInformation.type == SENSE_KEY_SPECIFIC_FIELD_POINTER)
            {
                if (senseFields.senseKeySpecificInformation.field.cdbOrData &&
                    senseFields.senseKeySpecificInformation.field.fieldPointer == 3)
                {
                    set_Hack_SCSI_No_Mode_Sub_Pages(device, true, PH_BY_PROBE);
                }
            }
            else
            {
                // no sense key specific information, so we need to check a few other things to decide when this is
                // not supported.
                if (tenByte)
                {
                    increment_Hack_SCSI_Attempted_MP10s(device);
                    // only come into here if we have not previously read a log page page successfully.
                    if (device->drive_info.passThroughHacks.scsiHacks.successfulMP10s == 0 &&
                        device->drive_info.passThroughHacks.scsiHacks.attemptedMP10s >= MAX_MP10_ATTEMPTS &&
                        device->drive_info.passThroughHacks.scsiHacks.successfulMP6s == 0 &&
                        device->drive_info.passThroughHacks.scsiHacks.attemptedMP6s >= MAX_MP6_ATTEMPTS)
                    {
                        // we've attempted at least MAX_MP_ATTEMPTS to read a log page page and it has not been
                        // successful, so assume this device does not support log pages.
                        set_Hack_SCSI_No_Mode_Pages(device, true, PH_BY_PROBE);
                    }
                    else if (device->drive_info.passThroughHacks.scsiHacks.successfulMP10s == 0 &&
                             device->drive_info.passThroughHacks.scsiHacks.mp6sp0Success > 0 && subpageCode == 0)
                    {
                        set_Hack_SCSI_Mode6B_For_Subpage_Zero(device, true, PH_BY_PROBE);
                    }
                    else if (device->drive_info.passThroughHacks.scsiHacks.successfulMP10s == 0 &&
                             device->drive_info.passThroughHacks.scsiHacks.attemptedMP10s >= MAX_MP10_ATTEMPTS &&
                             device->drive_info.passThroughHacks.scsiHacks.successfulMP6s > 0 &&
                             !device->drive_info.passThroughHacks.scsiHacks.useMode6BForSubpageZero)
                    {
                        set_Hack_SCSI_Mode6_Bytes(device, true, PH_BY_PROBE);
                    }
                }
                else
                {
                    increment_Hack_SCSI_Attempted_MP6s(device);
                    // only come into here if we have not previously read a log page page successfully.
                    if (device->drive_info.passThroughHacks.scsiHacks.successfulMP6s == 0 &&
                        device->drive_info.passThroughHacks.scsiHacks.attemptedMP6s >= MAX_MP6_ATTEMPTS)
                    {
                        // we've attempted at least MAX_MP_ATTEMPTS to read a log page page and it has not been
                        // successful, so assume this device does not support log pages.
                        set_Hack_SCSI_No_Mode_Pages(device, true, PH_BY_PROBE);
                    }
                }
            }
        }
    }
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Mode_Sense_6(const tDevice* M_NONNULL device,
                                                      uint8_t                  pageCode,
                                                      uint8_t                  allocationLength,
                                                      uint8_t                  subPageCode,
                                                      bool                     DBD,
                                                      eScsiModePageControl     pageControl,
                                                      uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = UNKNOWN;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                           "Sending SCSI Mode Sense 6, page 0x%02" PRIx8 "\n", pageCode);
    cdb[CDB_OPERATION_CODE] = MODE_SENSE_6_CMD;
    if (DBD)
    {
        cdb[CDB_1] |= BIT3;
    }
    cdb[CDB_2] |= C_CAST(uint8_t, (pageControl & UINT8_C(0x03)) << 6);
    cdb[CDB_2] |= C_CAST(uint8_t, pageCode& UINT8_C(0x3F));
    cdb[CDB_3]        = subPageCode;
    cdb[CDB_4]        = allocationLength;
    cdb[CDB6_CONTROL] = set_Control_Field(false, false, false);
    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Mode Sense 6", ret);
    if (ret != SUCCESS) // && !has_Reported_ID_Provenance(device))//only setup these hacks if the
                        // device has not been looked up for results in our internal database-TJE
    {
        set_mode_sense_hacks(M_CONST_CAST(tDevice*, device), pageCode, subPageCode, false);
    }
    else
    {
        increment_Hack_SCSI_Successful_MP6s(M_CONST_CAST(tDevice*, device));
        if (subPageCode == 0)
        {
            increment_Hack_SCSI_MP6_SP0_Success(M_CONST_CAST(tDevice*, device));
        }
    }
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Mode_Sense_10(const tDevice* M_NONNULL device,
                                                       uint8_t                  pageCode,
                                                       uint32_t                 allocationLength,
                                                       uint8_t                  subPageCode,
                                                       bool                     DBD,
                                                       bool                     LLBAA,
                                                       eScsiModePageControl     pageControl,
                                                       uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                           "Sending SCSI Mode Sense 10, page 0x%02" PRIx8 "\n", pageCode);
    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = MODE_SENSE10;
    if (LLBAA)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (DBD)
    {
        cdb[CDB_1] |= BIT3;
    }
    cdb[CDB_2] |= C_CAST(uint8_t, (pageControl & UINT8_C(0x03)) << 6);
    cdb[CDB_2] |= C_CAST(uint8_t, pageCode& UINT8_C(0x3F));
    cdb[CDB_3]         = subPageCode;
    cdb[CDB_4]         = RESERVED; // reserved
    cdb[CDB_5]         = RESERVED; // reserved
    cdb[CDB_6]         = RESERVED; // reserved
    cdb[CDB_7]         = M_Byte1(allocationLength);
    cdb[CDB_8]         = M_Byte0(allocationLength);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);
    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Mode Sense 10", ret);
    if (ret != SUCCESS)
    {
        set_mode_sense_hacks(M_CONST_CAST(tDevice*, device), pageCode, subPageCode, true);
    }
    else
    {
        increment_Hack_SCSI_Successful_MP10s(M_CONST_CAST(tDevice*, device));
    }
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Mode_Select_6(const tDevice* M_NONNULL device,
                                                       uint8_t                  parameterListLength,
                                                       bool                     pageFormat,
                                                       bool                     savePages,
                                                       bool                     resetToDefaults,
                                                       uint8_t* M_NULLABLE      ptrData,
                                                       uint32_t                 dataSize)
{
    eReturnValues ret = UNKNOWN;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Mode Select 6\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = MODE_SELECT10;
    if (pageFormat)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (savePages)
    {
        cdb[CDB_1] |= BIT0;
    }
    if (resetToDefaults)
    {
        cdb[CDB_1] |= BIT1;
    }
    cdb[CDB_2]        = RESERVED;
    cdb[CDB_3]        = RESERVED;
    cdb[CDB_4]        = parameterListLength;
    cdb[CDB6_CONTROL] = set_Control_Field(false, false, false);
    // send the command
    if (parameterListLength > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Mode Select 6", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Mode_Select_10(const tDevice* M_NONNULL device,
                                                        uint16_t                 parameterListLength,
                                                        bool                     pageFormat,
                                                        bool                     savePages,
                                                        bool                     resetToDefaults,
                                                        uint8_t* M_NULLABLE      ptrData,
                                                        uint32_t                 dataSize)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Mode Select 10\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = MODE_SELECT10;
    if (pageFormat)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (savePages)
    {
        cdb[CDB_1] |= BIT0;
    }
    if (resetToDefaults)
    {
        cdb[CDB_1] |= BIT1;
    }
    cdb[CDB_2]         = RESERVED;
    cdb[CDB_3]         = RESERVED;
    cdb[CDB_4]         = RESERVED;
    cdb[CDB_5]         = RESERVED;
    cdb[CDB_6]         = RESERVED;
    cdb[CDB_7]         = M_Byte1(parameterListLength);
    cdb[CDB_8]         = M_Byte0(parameterListLength);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (parameterListLength > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Mode Select 10", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_Buffer(const tDevice* M_NONNULL device,
                                                      eWriteBufferMode         mode,
                                                      uint8_t                  modeSpecific,
                                                      uint8_t                  bufferID,
                                                      uint32_t                 bufferOffset,
                                                      uint32_t                 parameterListLength,
                                                      uint8_t*                 ptrData,
                                                      bool                     firstSegment,
                                                      bool                     lastSegment,
                                                      uint32_t                 timeoutSeconds)
{
    eReturnValues ret = UNKNOWN;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);
    uint32_t writeBufferTimeout = timeoutSeconds;
    if (writeBufferTimeout == 0)
    {
        writeBufferTimeout = DEFAULT_COMMAND_TIMEOUT * 2; // default to 30 seconds since this is most often used for
                                                          // FWDL and that activation can sometimes take more time
    }

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Write Buffer\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = WRITE_BUFFER_CMD;
    cdb[CDB_1]              = C_CAST(uint8_t, mode);
    cdb[CDB_1] |= C_CAST(uint8_t, (modeSpecific & UINT8_C(0x07)) << 5);
    cdb[CDB_2]         = bufferID;
    cdb[CDB_3]         = M_Byte2(bufferOffset);
    cdb[CDB_4]         = M_Byte1(bufferOffset);
    cdb[CDB_5]         = M_Byte0(bufferOffset);
    cdb[CDB_6]         = M_Byte2(parameterListLength);
    cdb[CDB_7]         = M_Byte1(parameterListLength);
    cdb[CDB_8]         = M_Byte0(parameterListLength);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (ptrData && parameterListLength != 0)
    {
        ret =
            scsi_Send_Cdb_Int(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, parameterListLength,
                              XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                              SPC3_SENSE_LEN, writeBufferTimeout, firstSegment, lastSegment);
    }
    else
    {
        ret = scsi_Send_Cdb_Int(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                                M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                                writeBufferTimeout, firstSegment, lastSegment);
    }
    print_tDevice_Return_Enum(device, "Write Buffer", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_Buffer_16(const tDevice* M_NONNULL device,
                                                         eWriteBufferMode         mode,
                                                         uint8_t                  modeSpecific,
                                                         uint8_t                  bufferID,
                                                         uint64_t                 bufferOffset,
                                                         uint32_t                 parameterListLength,
                                                         uint8_t*                 ptrData,
                                                         bool                     firstSegment,
                                                         bool                     lastSegment,
                                                         uint32_t                 timeoutSeconds)
{
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);
    const uint32_t timeout = timeoutSeconds == 0 ? DEFAULT_COMMAND_TIMEOUT * 2 : timeoutSeconds;
    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Write Buffer 16\n");

    cdb[CDB_OPERATION_CODE] = WRITE_BUFFER_16_CMD;
    cdb[CDB_1] = C_CAST(uint8_t, mode) | C_CAST(uint8_t, (modeSpecific & UINT8_C(0x07)) << 5);
    cdb[CDB_2] = M_Byte7(bufferOffset);
    cdb[CDB_3] = M_Byte6(bufferOffset);
    cdb[CDB_4] = M_Byte5(bufferOffset);
    cdb[CDB_5] = M_Byte4(bufferOffset);
    cdb[CDB_6] = M_Byte3(bufferOffset);
    cdb[CDB_7] = M_Byte2(bufferOffset);
    cdb[CDB_8] = M_Byte1(bufferOffset);
    cdb[CDB_9] = M_Byte0(bufferOffset);
    cdb[CDB_10] = M_Byte3(parameterListLength);
    cdb[CDB_11] = M_Byte2(parameterListLength);
    cdb[CDB_12] = M_Byte1(parameterListLength);
    cdb[CDB_13] = M_Byte0(parameterListLength);
    cdb[CDB_14] = bufferID;
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    const eReturnValues ret =
        scsi_Send_Cdb_Int(device, cdb, SIZE_OF_STACK_ARRAY(cdb), parameterListLength ? ptrData : M_NULLPTR,
                          parameterListLength, parameterListLength ? XFER_DATA_OUT : XFER_NO_DATA,
                          M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                          timeout, firstSegment, lastSegment);
    print_tDevice_Return_Enum(device, "Write Buffer 16", ret);
    return ret;
}

M_PARAM_RW(1)
static void set_vpd_hacks(tDevice* M_NONNULL device, uint8_t pageCode, bool cmdDt)
{
    // check if invalid field in CDB for VPD pages.
    senseDataFields senseFields;
    M_INITIALIZE_STRUCTURE(&senseFields, sizeof(senseDataFields));
    get_Sense_Data_Fields(M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                          &senseFields);
    if (senseFields.validStructure)
    {
        if (senseFields.scsiStatusCodes.senseKey == SENSE_KEY_ILLEGAL_REQUEST &&
            senseFields.scsiStatusCodes.asc == 0x24 && senseFields.scsiStatusCodes.ascq == 0 &&
            senseFields.senseKeySpecificInformation.senseKeySpecificValid &&
            senseFields.senseKeySpecificInformation.type == SENSE_KEY_SPECIFIC_FIELD_POINTER)
        {
            // this reported enough information to know what the error is, so we can use it to determine if we set a
            // hack or not.
            if (senseFields.senseKeySpecificInformation.field.cdbOrData &&
                senseFields.senseKeySpecificInformation.field.fieldPointer == 1)
            {
                // assume it did not like the evpd bit
                if (!cmdDt)
                {
                    set_Hack_SCSI_No_VPD_Pages(device, true, PH_BY_PROBE);
                }
            }
        }
        else if (senseFields.scsiStatusCodes.senseKey == SENSE_KEY_ILLEGAL_REQUEST)
        {
            // only checking for illegal request because not all USB devices are reporting correct asc, ascq for
            // unsupported pages.-TJE If hacks are not already set, we can set them here if there have not already
            // been other successful VPD reads. In the most common case, this code will read the list of supported
            // pages first, then only read those pages. However, it is possible that some code will just request a
            // VPD page. If there has been at least 1 successful read before and the no VPD hack is not set, then do
            // not turn off VPD pages for no reason.
            increment_Hack_SCSI_Attempted_VPDs(device);
            // only come into here if we have not previously read a VPD page successfully.
            if (device->drive_info.passThroughHacks.scsiHacks.successfulVPDs == 0 && pageCode == 0 &&
                !device->drive_info.passThroughHacks.scsiHacks.unitSNAvailable)
            {
                // assume that since the list of supported pages was requested that this device does not
                // support VPD pages at all. This is a reasonable assumption to make and should help with USB drives
                set_Hack_SCSI_No_VPD_Pages(device, true, PH_BY_PROBE);
            }
            if (device->drive_info.passThroughHacks.scsiHacks.successfulVPDs == 0 &&
                device->drive_info.passThroughHacks.scsiHacks.attemptedVPDs >= MAX_VPD_ATTEMPTS)
            {
                // we've attempted at least MAX_VPD_ATTEMPTS to read a VPD page and it has not been successful,
                // so assume this device does not support VPD pages.
                set_Hack_SCSI_No_VPD_Pages(device, true, PH_BY_PROBE);
            }
        }
    }
}

//! \brief copies inquiry data to tDevice and updates SCSI version from this data.
//! \param device the device structure to update
//! \param pdata pointer to the inquiry data
//! \param dataLength length of the inquiry data
M_PARAM_RW(1)
M_PARAM_RO_SIZE(2, 3)
static void set_inq_version(tDevice* M_NONNULL device, const uint8_t* M_NONNULL pdata, uint32_t dataLength)
{
    if (pdata != device->drive_info.scsiVpdData.inquiryData)
    {
        // this should only be copying std inquiry data to thislocation in the device struct to keep it up to
        // date each time an inquiry is sent to the drive.
        if (0 != safe_memcpy(device->drive_info.scsiVpdData.inquiryData,
                             sizeof(device->drive_info.scsiVpdData.inquiryData), pdata,
                             M_Min(dataLength, SPC_INQ_DATA_LEN)))
        {
            perror("Error copying SCSI Inquiry data to tDevice");
            return;
        }
    }
    
    // changing this to one of these version numbers to keep the rest
    // of the library code that would use this simple. - TJE
    M_CONST_CAST(tDevice*, device)->drive_info.scsiVersion = get_SCSI_Version_From_Raw_Inquiry(pdata, dataLength);
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Inquiry(const tDevice* M_NONNULL device,
                                                 uint8_t* M_NONNULL       pdata,
                                                 uint32_t                 dataLength,
                                                 uint8_t                  pageCode,
                                                 bool                     evpd,
                                                 bool                     cmdDt)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);

    if (evpd)
    {
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                               "Sending SCSI Inquiry, VPD = %02" PRIX8 "h\n", pageCode);
    }
    else if (cmdDt)
    {
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                               "Sending SCSI Inquiry, CmdDt = %02" PRIX8 "h\n", pageCode);
    }
    else
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Inquiry\n");
    }

    cdb[CDB_OPERATION_CODE] = INQUIRY_CMD;
    if (evpd)
    {
        cdb[CDB_1] |= BIT0;
    }
    if (cmdDt)
    {
        cdb[CDB_1] |= BIT1;
    }
    cdb[CDB_2]        = pageCode;
    cdb[CDB_3]        = M_Byte1(dataLength);
    cdb[CDB_4]        = M_Byte0(dataLength);
    cdb[CDB6_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (dataLength > 0)
    {
        explicit_zeroes(pdata, dataLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), pdata, dataLength, XFER_DATA_IN,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
        if (ret == SUCCESS && !evpd && !cmdDt && pageCode == 0)
        {
            set_inq_version(M_CONST_CAST(tDevice*, device), pdata, dataLength);
        }
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Inquiry", ret);
    if (ret != SUCCESS && evpd)
    {
        set_vpd_hacks(M_CONST_CAST(tDevice*, device), pageCode, cmdDt);
    }
    else if (ret == SUCCESS && evpd)
    {
        // increment this since we got a successful command completion.
        // NOTE: This does not validate the page code is correct, but that should be added at some point-TJE
        increment_Hack_SCSI_Successful_VPDs(M_CONST_CAST(tDevice*, device));
    }

    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_Media_Serial_Number(const tDevice* M_NONNULL device,
                                                                  uint32_t                 allocationLength,
                                                                  uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read Media Serial Number\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = READ_MEDIA_SERIAL_NUMBER;
    cdb[CDB_1] |= 0x01; // service action
    cdb[CDB_2]         = RESERVED;
    cdb[CDB_3]         = RESERVED;
    cdb[CDB_4]         = RESERVED;
    cdb[CDB_5]         = RESERVED;
    cdb[CDB_6]         = M_Byte3(allocationLength);
    cdb[CDB_7]         = M_Byte2(allocationLength);
    cdb[CDB_8]         = M_Byte1(allocationLength);
    cdb[CDB_9]         = M_Byte0(allocationLength);
    cdb[CDB_10]        = RESERVED;
    cdb[CDB12_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read Media Serial Number", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_Attribute(const tDevice* M_NONNULL device,
                                                        uint8_t                  serviceAction,
                                                        uint32_t                 restricted,
                                                        uint8_t                  logicalVolumeNumber,
                                                        uint8_t                  partitionNumber,
                                                        uint16_t                 firstAttributeIdentifier,
                                                        uint32_t                 allocationLength,
                                                        bool                     cacheBit,
                                                        uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read Attribute\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = READ_ATTRIBUTE;
    cdb[CDB_1]              = serviceAction & 0x1F;
    cdb[CDB_2]              = M_Byte2(restricted);
    cdb[CDB_3]              = M_Byte1(restricted);
    cdb[CDB_4]              = M_Byte0(restricted);
    cdb[CDB_5]              = logicalVolumeNumber;
    cdb[CDB_6]              = RESERVED;
    cdb[CDB_7]              = partitionNumber;
    cdb[CDB_8]              = M_Byte1(firstAttributeIdentifier);
    cdb[CDB_9]              = M_Byte0(firstAttributeIdentifier);
    cdb[CDB_10]             = M_Byte3(allocationLength);
    cdb[CDB_11]             = M_Byte2(allocationLength);
    cdb[CDB_12]             = M_Byte1(allocationLength);
    cdb[CDB_13]             = M_Byte0(allocationLength);
    cdb[CDB_14]             = RESERVED;
    if (cacheBit)
    {
        cdb[CDB_14] |= BIT0;
    }
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read Attribute", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_Buffer(const tDevice* M_NONNULL device,
                                                     uint8_t                  mode,
                                                     uint8_t                  bufferID,
                                                     uint32_t                 bufferOffset,
                                                     uint32_t                 allocationLength,
                                                     uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read Buffer\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = READ_BUFFER_CMD;
    // set the mode
    cdb[CDB_1] = mode; // &0x1F;//removed this &0x1F in order to get internal status log going. Looks like some reserved
                       // bits may be used in a newer spec or something that I don't have yet. - TJE
    // buffer ID
    cdb[CDB_2]         = bufferID;
    cdb[CDB_3]         = M_Byte2(bufferOffset);
    cdb[CDB_4]         = M_Byte1(bufferOffset);
    cdb[CDB_5]         = M_Byte0(bufferOffset);
    cdb[CDB_6]         = M_Byte2(allocationLength);
    cdb[CDB_7]         = M_Byte1(allocationLength);
    cdb[CDB_8]         = M_Byte0(allocationLength);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read Buffer", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_Buffer_16(const tDevice* M_NONNULL device,
                                                        uint8_t                  mode,
                                                        uint8_t                  modeSpecific,
                                                        uint8_t                  bufferID,
                                                        uint64_t                 bufferOffset,
                                                        uint32_t                 allocationLength,
                                                        uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read Buffer 16\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = READ_BUFFER_16_CMD;
    // set the mode
    cdb[CDB_1] = mode & UINT8_C(0x1F);
    cdb[CDB_1] |= C_CAST(uint8_t, modeSpecific << 5);
    cdb[CDB_2]  = M_Byte7(bufferOffset);
    cdb[CDB_3]  = M_Byte6(bufferOffset);
    cdb[CDB_4]  = M_Byte5(bufferOffset);
    cdb[CDB_5]  = M_Byte4(bufferOffset);
    cdb[CDB_6]  = M_Byte3(bufferOffset);
    cdb[CDB_7]  = M_Byte2(bufferOffset);
    cdb[CDB_8]  = M_Byte1(bufferOffset);
    cdb[CDB_9]  = M_Byte0(bufferOffset);
    cdb[CDB_10] = M_Byte3(allocationLength);
    cdb[CDB_11] = M_Byte2(allocationLength);
    cdb[CDB_12] = M_Byte1(allocationLength);
    cdb[CDB_13] = M_Byte0(allocationLength);
    // buffer ID
    cdb[CDB_14]        = bufferID;
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read Buffer 16", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Receive_Diagnostic_Results(const tDevice* M_NONNULL device,
                                                                    bool                     pcv,
                                                                    uint8_t                  pageCode,
                                                                    uint16_t                 allocationLength,
                                                                    uint8_t* M_NULLABLE      ptrData,
                                                                    uint32_t                 timeoutSeconds)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                           "Sending SCSI Receive Diagnostic Results, page code = 0x%02" PRIX8 "\n",
                                           pageCode);

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = RECEIVE_DIAGNOSTIC_RESULTS;
    if (pcv)
    {
        cdb[CDB_1] |= BIT0;
    }
    cdb[CDB_2]        = pageCode;
    cdb[CDB_3]        = M_Byte1(allocationLength);
    cdb[CDB_4]        = M_Byte0(allocationLength);
    cdb[CDB6_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, timeoutSeconds);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            timeoutSeconds);
    }
    print_tDevice_Return_Enum(device, "Receive Diagnostic Results", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Remove_I_T_Nexus(const tDevice* M_NONNULL device,
                                                          uint32_t                 parameterListLength,
                                                          uint8_t* M_NULLABLE      ptrData,
                                                          uint32_t                 dataSize)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Remove I_T Nexus\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = REMOVE_I_T_NEXUS;
    cdb[CDB_1]              = 0x0C;
    cdb[CDB_2]              = RESERVED;
    cdb[CDB_3]              = RESERVED;
    cdb[CDB_4]              = RESERVED;
    cdb[CDB_5]              = RESERVED;
    cdb[CDB_6]              = M_Byte3(parameterListLength);
    cdb[CDB_7]              = M_Byte2(parameterListLength);
    cdb[CDB_8]              = M_Byte1(parameterListLength);
    cdb[CDB_9]              = M_Byte0(parameterListLength);
    cdb[CDB_10]             = RESERVED;
    cdb[CDB12_CONTROL]      = 0;

    // send the command
    if (parameterListLength > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Remove I_T Nexus", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Report_Aliases(const tDevice* M_NONNULL device,
                                                        uint32_t                 allocationLength,
                                                        uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Report Aliases\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = REPORT_ALIASES_CMD;
    cdb[CDB_1]              = 0x0B;
    cdb[CDB_2]              = RESERVED;
    cdb[CDB_3]              = RESERVED;
    cdb[CDB_4]              = RESERVED;
    cdb[CDB_5]              = RESERVED;
    cdb[CDB_6]              = M_Byte3(allocationLength);
    cdb[CDB_7]              = M_Byte2(allocationLength);
    cdb[CDB_8]              = M_Byte1(allocationLength);
    cdb[CDB_9]              = M_Byte0(allocationLength);
    cdb[CDB_10]             = RESERVED;
    cdb[CDB12_CONTROL]      = 0;

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Report Aliases", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Report_Identifying_Information(const tDevice* M_NONNULL device,
                                                                        uint16_t                 restricted,
                                                                        uint32_t                 allocationLength,
                                                                        uint8_t             identifyingInformationType,
                                                                        uint8_t* M_NULLABLE ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Report Identifying Information\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = REPORT_IDENTIFYING_INFORMATION;
    cdb[CDB_1]              = 0x05;
    cdb[CDB_2]              = RESERVED;
    cdb[CDB_3]              = RESERVED;
    cdb[CDB_4]              = M_Byte1(restricted); // SCC2
    cdb[CDB_5]              = M_Byte0(restricted);
    cdb[CDB_6]              = M_Byte3(allocationLength);
    cdb[CDB_7]              = M_Byte2(allocationLength);
    cdb[CDB_8]              = M_Byte1(allocationLength);
    cdb[CDB_9]              = M_Byte0(allocationLength);
    // SPC-5 6.31 Table 245/246: IDENTIFYING INFORMATION TYPE = 7-bit field in b10
    // bits 7:1 (b10 bit 0 = Restricted). Same layout as SET IDENTIFYING
    // INFORMATION, hence type << 1 with bit 0 left reserved.
    cdb[CDB_10]             = C_CAST(uint8_t, identifyingInformationType << 1);
    cdb[CDB12_CONTROL]      = 0;

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Report Identifying Information", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Report_Luns(const tDevice* M_NONNULL device,
                                                     uint8_t                  selectReport,
                                                     uint32_t                 allocationLength,
                                                     uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Report LUNs\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = REPORT_LUNS_CMD;
    cdb[CDB_1]              = RESERVED;
    cdb[CDB_2]              = selectReport;
    cdb[CDB_3]              = RESERVED;
    cdb[CDB_4]              = RESERVED;
    cdb[CDB_5]              = RESERVED;
    cdb[CDB_6]              = M_Byte3(allocationLength);
    cdb[CDB_7]              = M_Byte2(allocationLength);
    cdb[CDB_8]              = M_Byte1(allocationLength);
    cdb[CDB_9]              = M_Byte0(allocationLength);
    cdb[CDB_10]             = RESERVED;
    cdb[CDB12_CONTROL]      = 0;

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Report LUNs", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Report_Priority(const tDevice* M_NONNULL device,
                                                         uint8_t                  priorityReported,
                                                         uint32_t                 allocationLength,
                                                         uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Report Priority\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = REPORT_PRIORITY_CMD;
    cdb[CDB_1]              = 0x0E;
    cdb[CDB_2]              = C_CAST(uint8_t, (priorityReported & 0x03) << 6);
    cdb[CDB_3]              = RESERVED;
    cdb[CDB_4]              = RESERVED;
    cdb[CDB_5]              = RESERVED;
    cdb[CDB_6]              = M_Byte3(allocationLength);
    cdb[CDB_7]              = M_Byte2(allocationLength);
    cdb[CDB_8]              = M_Byte1(allocationLength);
    cdb[CDB_9]              = M_Byte0(allocationLength);
    cdb[CDB_10]             = RESERVED;
    cdb[CDB12_CONTROL]      = 0;

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Report Priority", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Report_Supported_Task_Management_Functions(const tDevice* M_NONNULL device,
                                                                                    bool                     repd,
                                                                                    uint32_t allocationLength,
                                                                                    uint8_t* M_NULLABLE ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES,
                                 "Sending SCSI Report Supported Task Management Functions\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = REPORT_SUPPORTED_TASK_MANAGEMENT_FUNCS;
    cdb[CDB_1]              = 0x0D;
    if (repd)
    {
        cdb[CDB_2] |= BIT7;
    }
    cdb[CDB_3]         = RESERVED;
    cdb[CDB_4]         = RESERVED;
    cdb[CDB_5]         = RESERVED;
    cdb[CDB_6]         = M_Byte3(allocationLength);
    cdb[CDB_7]         = M_Byte2(allocationLength);
    cdb[CDB_8]         = M_Byte1(allocationLength);
    cdb[CDB_9]         = M_Byte0(allocationLength);
    cdb[CDB_10]        = RESERVED;
    cdb[CDB12_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Report Supported Task Management Functions", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Report_Timestamp(const tDevice* M_NONNULL device,
                                                          uint32_t                 allocationLength,
                                                          uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);
    ScsiIoCtx scsiIoCtx;
    M_INITIALIZE_STRUCTURE(&scsiIoCtx, sizeof(ScsiIoCtx));

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Report Timestamp\n");

    // Set up the CDB.
    cdb[CDB_OPERATION_CODE] = REPORT_SUPPORTED_TASK_MANAGEMENT_FUNCS;
    cdb[CDB_1]              = 0x0F;
    cdb[CDB_2]              = RESERVED;
    cdb[CDB_3]              = RESERVED;
    cdb[CDB_4]              = RESERVED;
    cdb[CDB_5]              = RESERVED;
    cdb[CDB_6]              = M_Byte3(allocationLength);
    cdb[CDB_7]              = M_Byte2(allocationLength);
    cdb[CDB_8]              = M_Byte1(allocationLength);
    cdb[CDB_9]              = M_Byte0(allocationLength);
    cdb[CDB_10]             = RESERVED;
    cdb[CDB12_CONTROL]      = 0;

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Report Timestamp", ret);
    return ret;
}

M_PARAM_RO(6)
OPENSEA_TRANSPORT_API eReturnValues scsi_SecurityProtocol_Out(const tDevice* M_NONNULL device,
                                                              uint8_t                  securityProtocol,
                                                              uint16_t                 securityProtocolSpecific,
                                                              bool                     inc512,
                                                              uint32_t                 transferLength,
                                                              uint8_t* M_NULLABLE      ptrData,
                                                              uint32_t                 timeout)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);
    uint32_t dataLength = transferLength;

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Security Protocol Out\n");

    cdb[CDB_OPERATION_CODE] = SECURITY_PROTOCOL_OUT;
    cdb[CDB_1]              = securityProtocol;
    cdb[CDB_2]              = M_Byte1(securityProtocolSpecific);
    cdb[CDB_3]              = M_Byte0(securityProtocolSpecific);
    if (inc512)
    {
        cdb[CDB_4] |= BIT7;
        dataLength *= LEGACY_DRIVE_SEC_SIZE;
    }
    cdb[CDB_5]         = RESERVED;
    cdb[CDB_6]         = M_Byte3(transferLength);
    cdb[CDB_7]         = M_Byte2(transferLength);
    cdb[CDB_8]         = M_Byte1(transferLength);
    cdb[CDB_9]         = M_Byte0(transferLength);
    cdb[CDB_10]        = RESERVED;
    cdb[CDB12_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (ptrData && transferLength)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataLength,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, timeout);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN, timeout);
    }
    print_tDevice_Return_Enum(device, "Security Protocol Out", ret);

    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Set_Identifying_Information(const tDevice* M_NONNULL device,
                                                                     uint16_t                 restricted,
                                                                     uint32_t                 parameterListLength,
                                                                     uint8_t             identifyingInformationType,
                                                                     uint8_t* M_NULLABLE ptrData,
                                                                     uint32_t            dataSize)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Set Identifying Information\n");

    cdb[CDB_OPERATION_CODE] = SET_IDENTIFYING_INFORMATION;
    cdb[CDB_1]              = 0x06;
    cdb[CDB_2]              = RESERVED;
    cdb[CDB_3]              = RESERVED;
    cdb[CDB_4]              = M_Byte1(restricted); // SCC
    cdb[CDB_5]              = M_Byte0(restricted);
    cdb[CDB_6]              = M_Byte3(parameterListLength);
    cdb[CDB_7]              = M_Byte2(parameterListLength);
    cdb[CDB_8]              = M_Byte1(parameterListLength);
    cdb[CDB_9]              = M_Byte0(parameterListLength);
    cdb[CDB_10]             = C_CAST(uint8_t, identifyingInformationType << 1);
    cdb[CDB12_CONTROL]      = 0;

    // send the command
    if (parameterListLength > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Set Identifying Information", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Set_Priority(const tDevice* M_NONNULL device,
                                                      uint8_t                  I_T_L_NexusToSet,
                                                      uint32_t                 parameterListLength,
                                                      uint8_t* M_NULLABLE      ptrData,
                                                      uint32_t                 dataSize)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Set Priority\n");

    cdb[CDB_OPERATION_CODE] = SET_PRIORITY_CMD;
    cdb[CDB_1]              = 0x0E;
    cdb[CDB_2]              = C_CAST(uint8_t, (I_T_L_NexusToSet & 0x03) << 6); // only bits 1:0 are valid on this input
    cdb[CDB_3]              = RESERVED;
    cdb[CDB_4]              = RESERVED;
    cdb[CDB_5]              = RESERVED;
    cdb[CDB_6]              = M_Byte3(parameterListLength);
    cdb[CDB_7]              = M_Byte2(parameterListLength);
    cdb[CDB_8]              = M_Byte1(parameterListLength);
    cdb[CDB_9]              = M_Byte0(parameterListLength);
    cdb[CDB_10]             = RESERVED;
    cdb[CDB12_CONTROL]      = 0;

    // send the command
    if (parameterListLength > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Set Priority", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Set_Target_Port_Groups(const tDevice* M_NONNULL device,
                                                                uint32_t                 parameterListLength,
                                                                uint8_t* M_NULLABLE      ptrData,
                                                                uint32_t                 dataSize)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Set Target Port Groups\n");

    cdb[CDB_OPERATION_CODE] = SET_TARGET_PORT_GROUPS_CMD;
    cdb[CDB_1]              = 0x0A;
    cdb[CDB_2]              = RESERVED;
    cdb[CDB_3]              = RESERVED;
    cdb[CDB_4]              = RESERVED;
    cdb[CDB_5]              = RESERVED;
    cdb[CDB_6]              = M_Byte3(parameterListLength);
    cdb[CDB_7]              = M_Byte2(parameterListLength);
    cdb[CDB_8]              = M_Byte1(parameterListLength);
    cdb[CDB_9]              = M_Byte0(parameterListLength);
    cdb[CDB_10]             = RESERVED;
    cdb[CDB12_CONTROL]      = 0;

    // send the command
    if (parameterListLength > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Set Target Port Groups", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Set_Timestamp(const tDevice* M_NONNULL device,
                                                       uint32_t                 parameterListLength,
                                                       uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Set Timestamp\n");

    cdb[CDB_OPERATION_CODE] = SET_TIMESTAMP_CMD;
    cdb[CDB_1]              = 0x0F;
    cdb[CDB_2]              = RESERVED;
    cdb[CDB_3]              = RESERVED;
    cdb[CDB_4]              = RESERVED;
    cdb[CDB_5]              = RESERVED;
    cdb[CDB_6]              = M_Byte3(parameterListLength);
    cdb[CDB_7]              = M_Byte2(parameterListLength);
    cdb[CDB_8]              = M_Byte1(parameterListLength);
    cdb[CDB_9]              = M_Byte0(parameterListLength);
    cdb[CDB_10]             = RESERVED;
    cdb[CDB12_CONTROL]      = 0;

    // send the command
    if (parameterListLength > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, parameterListLength,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Set Timestamp", ret);
    return ret;
}

M_PARAM_RO(1)
M_PARAM_WO(2)
OPENSEA_TRANSPORT_API eReturnValues scsi_Test_Unit_Ready(const tDevice* M_NONNULL device, scsiStatus* pReturnStatus)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Test Unit Ready\n");

    cdb[CDB_OPERATION_CODE] = TEST_UNIT_READY_CMD;
    cdb[CDB_1]              = RESERVED;
    cdb[CDB_2]              = RESERVED;
    cdb[CDB_3]              = RESERVED;
    cdb[CDB_4]              = RESERVED;
    cdb[CDB6_CONTROL]       = 0;

    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    if (pReturnStatus)
    {
        get_Sense_Key_ASC_ASCQ_FRU(M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                                   &pReturnStatus->senseKey, &pReturnStatus->asc, &pReturnStatus->ascq,
                                   &pReturnStatus->fru);
    }
    // leave this here or else the verbose output gets confusing to look at when debugging- this only prints the ret
    // for the function, not the acs/acsq stuff
    print_tDevice_Return_Enum(device, "Test Unit Ready", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_Attribute(const tDevice* M_NONNULL device,
                                                         bool                     wtc,
                                                         uint32_t                 restricted,
                                                         uint8_t                  logicalVolumeNumber,
                                                         uint8_t                  partitionNumber,
                                                         uint32_t                 parameterListLength,
                                                         uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Write Attribute\n");

    cdb[CDB_OPERATION_CODE] = WRITE_ATTRIBUTE_CMD;
    if (wtc)
    {
        cdb[CDB_1] |= BIT0;
    }
    cdb[CDB_2]         = M_Byte2(restricted);
    cdb[CDB_3]         = M_Byte1(restricted);
    cdb[CDB_4]         = M_Byte0(restricted);
    cdb[CDB_5]         = logicalVolumeNumber;
    cdb[CDB_6]         = RESERVED;
    cdb[CDB_7]         = partitionNumber;
    cdb[CDB_8]         = RESERVED;
    cdb[CDB_9]         = RESERVED;
    cdb[CDB_10]        = M_Byte3(parameterListLength);
    cdb[CDB_11]        = M_Byte2(parameterListLength);
    cdb[CDB_12]        = M_Byte1(parameterListLength);
    cdb[CDB_13]        = M_Byte0(parameterListLength);
    cdb[CDB_14]        = RESERVED;
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (parameterListLength > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, parameterListLength,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Write Attribute", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Compare_And_Write(const tDevice* M_NONNULL device,
                                                           uint8_t                  wrprotect,
                                                           bool                     dpo,
                                                           bool                     fua,
                                                           uint64_t                 logicalBlockAddress,
                                                           uint8_t                  numberOfLogicalBlocks,
                                                           uint8_t                  groupNumber,
                                                           uint8_t* M_NULLABLE      ptrData,
                                                           uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Compare And Write\n");

    cdb[CDB_OPERATION_CODE] = COMPARE_AND_WRITE;
    cdb[CDB_1]              = C_CAST(uint8_t, C_CAST(uint8_t, (wrprotect & UINT8_C(0x07)) << 5));
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (fua)
    {
        cdb[CDB_1] |= BIT3;
    }
    cdb[CDB_2]         = M_Byte7(logicalBlockAddress);
    cdb[CDB_3]         = M_Byte6(logicalBlockAddress);
    cdb[CDB_4]         = M_Byte5(logicalBlockAddress);
    cdb[CDB_5]         = M_Byte4(logicalBlockAddress);
    cdb[CDB_6]         = M_Byte3(logicalBlockAddress);
    cdb[CDB_7]         = M_Byte2(logicalBlockAddress);
    cdb[CDB_8]         = M_Byte1(logicalBlockAddress);
    cdb[CDB_9]         = M_Byte0(logicalBlockAddress);
    cdb[CDB_10]        = RESERVED;
    cdb[CDB_11]        = RESERVED;
    cdb[CDB_12]        = RESERVED;
    cdb[CDB_13]        = numberOfLogicalBlocks;
    cdb[CDB_14]        = C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (numberOfLogicalBlocks > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Compare And Write", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Format_Unit(const tDevice* M_NONNULL device,
                                                     uint8_t                  fmtpInfo,
                                                     bool                     longList,
                                                     bool                     fmtData,
                                                     bool                     cmplst,
                                                     uint8_t                  defectListFormat,
                                                     uint8_t                  vendorSpecific,
                                                     uint8_t* M_NULLABLE      ptrData,
                                                     uint32_t                 dataSize,
                                                     uint8_t                  ffmt,
                                                     uint32_t                 timeoutSeconds)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Format Unit\n");

    if (!ptrData && fmtData)
    {
        return BAD_PARAMETER;
    }

    cdb[CDB_OPERATION_CODE] = SCSI_FORMAT_UNIT_CMD;
    cdb[CDB_1]              = C_CAST(uint8_t, (fmtpInfo & UINT8_C(0x03)) << 6);
    if (longList)
    {
        cdb[CDB_1] |= BIT5;
    }
    if (fmtData)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (cmplst)
    {
        cdb[CDB_1] |= BIT3;
    }
    cdb[CDB_1] |= C_CAST(uint8_t, (defectListFormat & UINT8_C(0x07)));
    cdb[CDB_2]        = vendorSpecific;
    cdb[CDB_3]        = RESERVED;             // used to be marked obsolete
    cdb[CDB_4]        = ffmt & UINT8_C(0x03); // used to be marked obsolete
    cdb[CDB6_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (fmtData)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, timeoutSeconds);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            timeoutSeconds);
    }
    print_tDevice_Return_Enum(device, "Format Unit", ret);
    return ret;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Format_With_Preset(const tDevice* M_NONNULL device,
                                                            bool                     immed,
                                                            bool                     fmtmaxlba,
                                                            uint32_t                 presetID,
                                                            uint32_t                 timeoutSeconds)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Format With Preset\n");

    cdb[CDB_OPERATION_CODE] = SCSI_FORMAT_WITH_PRESET_CMD;
    if (immed)
    {
        cdb[CDB_1] |= BIT7;
    }
    if (fmtmaxlba)
    {
        cdb[CDB_1] |= BIT6;
    }
    cdb[CDB_2]         = M_Byte3(presetID);
    cdb[CDB_3]         = M_Byte2(presetID);
    cdb[CDB_4]         = M_Byte1(presetID);
    cdb[CDB_5]         = M_Byte0(presetID);
    cdb[CDB_6]         = RESERVED;
    cdb[CDB_7]         = RESERVED;
    cdb[CDB_8]         = RESERVED;
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    ret =
        scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                      M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN, timeoutSeconds);
    print_tDevice_Return_Enum(device, "Format With Preset", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Get_Lba_Status(const tDevice* M_NONNULL device,
                                                        uint64_t                 logicalBlockAddress,
                                                        uint32_t                 allocationLength,
                                                        uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Get LBA Status\n");

    cdb[CDB_OPERATION_CODE] = GET_LBA_STATUS;
    cdb[CDB_1]              = 0x12;
    cdb[CDB_2]              = M_Byte7(logicalBlockAddress);
    cdb[CDB_3]              = M_Byte6(logicalBlockAddress);
    cdb[CDB_4]              = M_Byte5(logicalBlockAddress);
    cdb[CDB_5]              = M_Byte4(logicalBlockAddress);
    cdb[CDB_6]              = M_Byte3(logicalBlockAddress);
    cdb[CDB_7]              = M_Byte2(logicalBlockAddress);
    cdb[CDB_8]              = M_Byte1(logicalBlockAddress);
    cdb[CDB_9]              = M_Byte0(logicalBlockAddress);
    cdb[CDB_10]             = M_Byte3(allocationLength);
    cdb[CDB_11]             = M_Byte2(allocationLength);
    cdb[CDB_12]             = M_Byte1(allocationLength);
    cdb[CDB_13]             = M_Byte0(allocationLength);
    cdb[CDB_14]             = RESERVED;
    cdb[CDB16_CONTROL]      = 0;

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Get LBA Status", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Orwrite_16(const tDevice* M_NONNULL device,
                                                    uint8_t                  orProtect,
                                                    bool                     dpo,
                                                    bool                     fua,
                                                    uint64_t                 logicalBlockAddress,
                                                    uint32_t                 transferLengthBlocks,
                                                    uint8_t                  groupNumber,
                                                    uint8_t* M_NULLABLE      ptrData,
                                                    uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI ORWrite 16\n");

    cdb[CDB_OPERATION_CODE] = ORWRITE_16;
    cdb[CDB_1]              = C_CAST(uint8_t, (orProtect & 0x07) << 5);
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (fua)
    {
        cdb[CDB_1] |= BIT3;
    }
    cdb[CDB_2]         = M_Byte7(logicalBlockAddress);
    cdb[CDB_3]         = M_Byte6(logicalBlockAddress);
    cdb[CDB_4]         = M_Byte5(logicalBlockAddress);
    cdb[CDB_5]         = M_Byte4(logicalBlockAddress);
    cdb[CDB_6]         = M_Byte3(logicalBlockAddress);
    cdb[CDB_7]         = M_Byte2(logicalBlockAddress);
    cdb[CDB_8]         = M_Byte1(logicalBlockAddress);
    cdb[CDB_9]         = M_Byte0(logicalBlockAddress);
    cdb[CDB_10]        = M_Byte3(transferLengthBlocks);
    cdb[CDB_11]        = M_Byte2(transferLengthBlocks);
    cdb[CDB_12]        = M_Byte1(transferLengthBlocks);
    cdb[CDB_13]        = M_Byte0(transferLengthBlocks);
    cdb[CDB_14]        = C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (transferLengthBlocks > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "ORWrite 16", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Orwrite_32(const tDevice* M_NONNULL device,
                                                    uint8_t                  bmop,
                                                    uint8_t                  previousGenProcessing,
                                                    uint8_t                  groupNumber,
                                                    uint8_t                  orProtect,
                                                    bool                     dpo,
                                                    bool                     fua,
                                                    uint64_t                 logicalBlockAddress,
                                                    uint32_t                 expectedORWgen,
                                                    uint32_t                 newORWgen,
                                                    uint32_t                 transferLengthBlocks,
                                                    uint8_t* M_NULLABLE      ptrData,
                                                    uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_32);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI ORWrite 32\n");

    set_Typical_SCSI_32_CDB_Fields(cdb, ORWRITE_32, 0x000E, logicalBlockAddress, transferLengthBlocks,
                                   set_Control_Field(false, false, false));
    set_SCSI_32B_PI_Fields(cdb, groupNumber, orProtect, 0, 0, 0);

    cdb[CDB_2] = bmop & 0x07;
    cdb[CDB_3] = previousGenProcessing & 0x0F;
    if (dpo)
    {
        cdb[CDB_10] |= BIT4;
    }
    if (fua)
    {
        cdb[CDB_10] |= BIT3;
    }
    cdb[CDB_11] = RESERVED;
    cdb[CDB_20] = M_Byte3(expectedORWgen);
    cdb[CDB_21] = M_Byte2(expectedORWgen);
    cdb[CDB_22] = M_Byte1(expectedORWgen);
    cdb[CDB_23] = M_Byte0(expectedORWgen);
    cdb[CDB_24] = M_Byte3(newORWgen);
    cdb[CDB_25] = M_Byte2(newORWgen);
    cdb[CDB_26] = M_Byte1(newORWgen);
    cdb[CDB_27] = M_Byte0(newORWgen);

    // send the command
    if (transferLengthBlocks > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "ORWrite 32", ret);
    return ret;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Prefetch_10(const tDevice* M_NONNULL device,
                                                     bool                     immediate,
                                                     uint32_t                 logicalBlockAddress,
                                                     uint8_t                  groupNumber,
                                                     uint16_t                 prefetchLength)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Pre-Fetch 10\n");

    cdb[CDB_OPERATION_CODE] = PRE_FETCH_10;
    if (immediate)
    {
        cdb[CDB_1] |= BIT1;
    }
    cdb[CDB_2]         = M_Byte3(logicalBlockAddress);
    cdb[CDB_3]         = M_Byte2(logicalBlockAddress);
    cdb[CDB_4]         = M_Byte1(logicalBlockAddress);
    cdb[CDB_5]         = M_Byte0(logicalBlockAddress);
    cdb[CDB_6]         = C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    cdb[CDB_7]         = M_Byte1(prefetchLength);
    cdb[CDB_8]         = M_Byte0(prefetchLength);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Pre-Fetch 10", ret);
    return ret;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Prefetch_16(const tDevice* M_NONNULL device,
                                                     bool                     immediate,
                                                     uint64_t                 logicalBlockAddress,
                                                     uint8_t                  groupNumber,
                                                     uint32_t                 prefetchLength)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Pre-Fetch 16\n");

    cdb[CDB_OPERATION_CODE] = PRE_FETCH_16;
    if (immediate)
    {
        cdb[CDB_1] |= BIT1;
    }
    cdb[CDB_2]         = M_Byte7(logicalBlockAddress);
    cdb[CDB_3]         = M_Byte6(logicalBlockAddress);
    cdb[CDB_4]         = M_Byte5(logicalBlockAddress);
    cdb[CDB_5]         = M_Byte4(logicalBlockAddress);
    cdb[CDB_6]         = M_Byte3(logicalBlockAddress);
    cdb[CDB_7]         = M_Byte2(logicalBlockAddress);
    cdb[CDB_8]         = M_Byte1(logicalBlockAddress);
    cdb[CDB_9]         = M_Byte0(logicalBlockAddress);
    cdb[CDB_10]        = M_Byte3(prefetchLength);
    cdb[CDB_11]        = M_Byte2(prefetchLength);
    cdb[CDB_12]        = M_Byte1(prefetchLength);
    cdb[CDB_13]        = M_Byte0(prefetchLength);
    cdb[CDB_14]        = C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Pre-Fetch 16", ret);
    return ret;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Prevent_Allow_Medium_Removal(const tDevice* M_NONNULL device, uint8_t prevent)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Prevent Allow Medium Removal\n");

    cdb[CDB_OPERATION_CODE] = PREVENT_ALLOW_MEDIUM_REMOVAL;
    cdb[CDB_1]              = RESERVED;
    cdb[CDB_2]              = RESERVED;
    cdb[CDB_3]              = RESERVED;
    cdb[CDB_4]              = prevent & 0x03;
    cdb[CDB6_CONTROL]       = 0;

    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Prevent Allow Medium Removal", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_6(const tDevice* M_NONNULL device,
                                                uint32_t                 logicalBlockAddress,
                                                uint8_t                  transferLengthBlocks,
                                                uint8_t* M_NONNULL       ptrData,
                                                uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);

    if (ptrData == M_NULLPTR && transferLengthBlocks == 0)
    {
        // In read 6, transferlengthBlocks is zero, then we are reading 256 sectors of data, so we need to say this is a
        // bad parameter combination!!!
        return BAD_PARAMETER;
    }

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read 6\n");

    set_Typical_SCSI_6B_CDB_Fields(cdb, READ6, logicalBlockAddress, transferLengthBlocks,
                                   set_Control_Field(false, false, false));

    // send the command
    explicit_zeroes(ptrData, transferLengthBytes);
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                        XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Read 6", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_10(const tDevice* M_NONNULL device,
                                                 uint8_t                  rdProtect,
                                                 bool                     dpo,
                                                 bool                     fua,
                                                 bool                     rarc,
                                                 uint32_t                 logicalBlockAddress,
                                                 uint8_t                  groupNumber,
                                                 uint16_t                 transferLengthBlocks,
                                                 uint8_t*                 ptrData,
                                                 uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read 10\n");

    cdb[CDB_OPERATION_CODE] = READ10;
    cdb[CDB_1]              = C_CAST(uint8_t, (rdProtect & 0x07) << 5);
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (fua)
    {
        cdb[CDB_1] |= BIT3;
    }
    if (rarc)
    {
        cdb[CDB_1] |= BIT2;
    }
    cdb[CDB_2]         = M_Byte3(logicalBlockAddress);
    cdb[CDB_3]         = M_Byte2(logicalBlockAddress);
    cdb[CDB_4]         = M_Byte1(logicalBlockAddress);
    cdb[CDB_5]         = M_Byte0(logicalBlockAddress);
    cdb[CDB_6]         = C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    cdb[CDB_7]         = M_Byte1(transferLengthBlocks);
    cdb[CDB_8]         = M_Byte0(transferLengthBlocks);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (transferLengthBlocks > 0)
    {
        explicit_zeroes(ptrData, transferLengthBytes);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read 10", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_12(const tDevice* M_NONNULL device,
                                                 uint8_t                  rdProtect,
                                                 bool                     dpo,
                                                 bool                     fua,
                                                 bool                     rarc,
                                                 uint32_t                 logicalBlockAddress,
                                                 uint8_t                  groupNumber,
                                                 uint32_t                 transferLengthBlocks,
                                                 uint8_t*                 ptrData,
                                                 uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read 12\n");

    cdb[CDB_OPERATION_CODE] = READ12;
    cdb[CDB_1]              = C_CAST(uint8_t, (rdProtect & 0x07) << 5);
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (fua)
    {
        cdb[CDB_1] |= BIT3;
    }
    if (rarc)
    {
        cdb[CDB_1] |= BIT2;
    }
    cdb[CDB_2]         = M_Byte3(logicalBlockAddress);
    cdb[CDB_3]         = M_Byte2(logicalBlockAddress);
    cdb[CDB_4]         = M_Byte1(logicalBlockAddress);
    cdb[CDB_5]         = M_Byte0(logicalBlockAddress);
    cdb[CDB_6]         = M_Byte3(transferLengthBlocks);
    cdb[CDB_7]         = M_Byte2(transferLengthBlocks);
    cdb[CDB_8]         = M_Byte1(transferLengthBlocks);
    cdb[CDB_9]         = M_Byte0(transferLengthBlocks);
    cdb[CDB_10]        = C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    cdb[CDB12_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (transferLengthBlocks > 0)
    {
        explicit_zeroes(ptrData, transferLengthBytes);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read 12", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_16(const tDevice* M_NONNULL device,
                                                 uint8_t                  rdProtect,
                                                 bool                     dpo,
                                                 bool                     fua,
                                                 bool                     rarc,
                                                 uint64_t                 logicalBlockAddress,
                                                 uint8_t                  groupNumber,
                                                 uint32_t                 transferLengthBlocks,
                                                 uint8_t*                 ptrData,
                                                 uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read 16\n");

    cdb[CDB_OPERATION_CODE] = READ16;
    cdb[CDB_1]              = C_CAST(uint8_t, (rdProtect & 0x07) << 5);
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (fua)
    {
        cdb[CDB_1] |= BIT3;
    }
    if (rarc)
    {
        cdb[CDB_1] |= BIT2;
    }
    cdb[CDB_2]         = M_Byte7(logicalBlockAddress);
    cdb[CDB_3]         = M_Byte6(logicalBlockAddress);
    cdb[CDB_4]         = M_Byte5(logicalBlockAddress);
    cdb[CDB_5]         = M_Byte4(logicalBlockAddress);
    cdb[CDB_6]         = M_Byte3(logicalBlockAddress);
    cdb[CDB_7]         = M_Byte2(logicalBlockAddress);
    cdb[CDB_8]         = M_Byte1(logicalBlockAddress);
    cdb[CDB_9]         = M_Byte0(logicalBlockAddress);
    cdb[CDB_10]        = M_Byte3(transferLengthBlocks);
    cdb[CDB_11]        = M_Byte2(transferLengthBlocks);
    cdb[CDB_12]        = M_Byte1(transferLengthBlocks);
    cdb[CDB_13]        = M_Byte0(transferLengthBlocks);
    cdb[CDB_14]        = C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (transferLengthBlocks > 0)
    {
        explicit_zeroes(ptrData, transferLengthBytes);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read 16", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_32(const tDevice* M_NONNULL device,
                                                 uint8_t                  rdProtect,
                                                 bool                     dpo,
                                                 bool                     fua,
                                                 bool                     rarc,
                                                 uint64_t                 logicalBlockAddress,
                                                 uint8_t                  groupNumber,
                                                 uint32_t                 transferLengthBlocks,
                                                 uint8_t*                 ptrData,
                                                 uint32_t                 expectedInitialLogicalBlockRefTag,
                                                 uint16_t                 expectedLogicalBlockAppTag,
                                                 uint16_t                 logicalBlockAppTagMask,
                                                 uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_32);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read 32\n");

    set_Typical_SCSI_32_CDB_Fields(cdb, READ32, 0x0009, logicalBlockAddress, transferLengthBlocks,
                                   set_Control_Field(false, false, false));
    set_SCSI_32B_PI_Fields(cdb, groupNumber, rdProtect, expectedInitialLogicalBlockRefTag, expectedLogicalBlockAppTag,
                           logicalBlockAppTagMask);

    if (dpo)
    {
        cdb[CDB_10] |= BIT4;
    }
    if (fua)
    {
        cdb[CDB_10] |= BIT3;
    }
    if (rarc)
    {
        cdb[CDB_10] |= BIT2;
    }

    // send the command
    if (transferLengthBlocks > 0)
    {
        explicit_zeroes(ptrData, transferLengthBytes);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read 32", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_Defect_Data_10(const tDevice* M_NONNULL device,
                                                             bool                     requestPList,
                                                             bool                     requestGList,
                                                             uint8_t                  defectListFormat,
                                                             uint16_t                 allocationLength,
                                                             uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read Defect Data 10\n");

    cdb[CDB_OPERATION_CODE] = READ_DEFECT_DATA_10_CMD;
    cdb[CDB_1]              = RESERVED;
    if (requestPList)
    {
        cdb[CDB_2] |= BIT4;
    }
    if (requestGList)
    {
        cdb[CDB_2] |= BIT3;
    }
    cdb[CDB_2] |= C_CAST(uint8_t, defectListFormat& UINT8_C(0x07));
    cdb[CDB_3]         = RESERVED;
    cdb[CDB_4]         = RESERVED;
    cdb[CDB_5]         = RESERVED;
    cdb[CDB_6]         = RESERVED;
    cdb[CDB_7]         = M_Byte1(allocationLength);
    cdb[CDB_8]         = M_Byte0(allocationLength);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read Defect Data 10", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_Defect_Data_12(const tDevice* M_NONNULL device,
                                                             bool                     requestPList,
                                                             bool                     requestGList,
                                                             uint8_t                  defectListFormat,
                                                             uint32_t                 addressDescriptorIndex,
                                                             uint32_t                 allocationLength,
                                                             uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read Defect Data 12\n");

    cdb[CDB_OPERATION_CODE] = READ_DEFECT_DATA_12_CMD;
    if (requestPList)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (requestGList)
    {
        cdb[CDB_1] |= BIT3;
    }
    cdb[CDB_1] |= C_CAST(uint8_t, defectListFormat& UINT8_C(0x07));
    cdb[CDB_2]         = M_Byte3(addressDescriptorIndex);
    cdb[CDB_3]         = M_Byte2(addressDescriptorIndex);
    cdb[CDB_4]         = M_Byte1(addressDescriptorIndex);
    cdb[CDB_5]         = M_Byte0(addressDescriptorIndex);
    cdb[CDB_6]         = M_Byte3(allocationLength);
    cdb[CDB_7]         = M_Byte2(allocationLength);
    cdb[CDB_8]         = M_Byte1(allocationLength);
    cdb[CDB_9]         = M_Byte0(allocationLength);
    cdb[CDB_10]        = RESERVED;
    cdb[CDB12_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read Defect Data 12", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_Long_10(const tDevice* M_NONNULL device,
                                                      bool                     physicalBlock,
                                                      bool                     correctBit,
                                                      uint32_t                 logicalBlockAddress,
                                                      uint16_t                 byteTransferLength,
                                                      uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read Long 10\n");

    cdb[CDB_OPERATION_CODE] = READ_LONG_10;
    if (physicalBlock)
    {
        cdb[CDB_1] |= BIT2;
    }
    if (correctBit)
    {
        cdb[CDB_1] |= BIT1;
    }
    cdb[CDB_2]         = M_Byte3(logicalBlockAddress);
    cdb[CDB_3]         = M_Byte2(logicalBlockAddress);
    cdb[CDB_4]         = M_Byte1(logicalBlockAddress);
    cdb[CDB_5]         = M_Byte0(logicalBlockAddress);
    cdb[CDB_6]         = RESERVED;
    cdb[CDB_7]         = M_Byte1(byteTransferLength);
    cdb[CDB_8]         = M_Byte0(byteTransferLength);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (byteTransferLength > 0)
    {
        explicit_zeroes(ptrData, byteTransferLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, byteTransferLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read Long 10", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Read_Long_16(const tDevice* M_NONNULL device,
                                                      bool                     physicalBlock,
                                                      bool                     correctBit,
                                                      uint64_t                 logicalBlockAddress,
                                                      uint16_t                 byteTransferLength,
                                                      uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Read Long 16\n");

    cdb[CDB_OPERATION_CODE] = READ_LONG_16;
    cdb[CDB_1]              = 0x11; // service action
    cdb[CDB_2]              = M_Byte7(logicalBlockAddress);
    cdb[CDB_3]              = M_Byte6(logicalBlockAddress);
    cdb[CDB_4]              = M_Byte5(logicalBlockAddress);
    cdb[CDB_5]              = M_Byte4(logicalBlockAddress);
    cdb[CDB_6]              = M_Byte3(logicalBlockAddress);
    cdb[CDB_7]              = M_Byte2(logicalBlockAddress);
    cdb[CDB_8]              = M_Byte1(logicalBlockAddress);
    cdb[CDB_9]              = M_Byte0(logicalBlockAddress);
    cdb[CDB_10]             = RESERVED;
    cdb[CDB_11]             = RESERVED;
    cdb[CDB_12]             = M_Byte1(byteTransferLength);
    cdb[CDB_13]             = M_Byte0(byteTransferLength);
    if (physicalBlock)
    {
        cdb[CDB_14] |= BIT1;
    }
    if (correctBit)
    {
        cdb[CDB_14] |= BIT0;
    }
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (byteTransferLength > 0)
    {
        explicit_zeroes(ptrData, byteTransferLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, byteTransferLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Read Long 16", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Reassign_Blocks(const tDevice* M_NONNULL device,
                                                         bool                     longLBA,
                                                         bool                     longList,
                                                         uint32_t                 dataSize,
                                                         uint8_t* M_NONNULL       ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);

    if (ptrData == M_NULLPTR)
    {
        return BAD_PARAMETER;
    }

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Reassign Blocks\n");

    cdb[CDB_OPERATION_CODE] = REASSIGN_BLOCKS_6;
    if (longLBA)
    {
        cdb[CDB_1] |= BIT1;
    }
    if (longList)
    {
        cdb[CDB_1] |= BIT0;
    }
    cdb[CDB_2]        = RESERVED;
    cdb[CDB_3]        = RESERVED;
    cdb[CDB_4]        = RESERVED;
    cdb[CDB6_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize, XFER_DATA_OUT,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Reassign Blocks", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Report_Referrals(const tDevice* M_NONNULL device,
                                                          uint64_t                 logicalBlockAddress,
                                                          uint32_t                 allocationLength,
                                                          bool                     one_seg,
                                                          uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Report Referrals\n");

    cdb[CDB_OPERATION_CODE] = REPORT_REFERRALS;
    cdb[CDB_1]              = 0x13; // service action
    cdb[CDB_2]              = M_Byte7(logicalBlockAddress);
    cdb[CDB_3]              = M_Byte6(logicalBlockAddress);
    cdb[CDB_4]              = M_Byte5(logicalBlockAddress);
    cdb[CDB_5]              = M_Byte4(logicalBlockAddress);
    cdb[CDB_6]              = M_Byte3(logicalBlockAddress);
    cdb[CDB_7]              = M_Byte2(logicalBlockAddress);
    cdb[CDB_8]              = M_Byte1(logicalBlockAddress);
    cdb[CDB_9]              = M_Byte0(logicalBlockAddress);
    cdb[CDB_10]             = M_Byte3(allocationLength);
    cdb[CDB_11]             = M_Byte2(allocationLength);
    cdb[CDB_12]             = M_Byte1(allocationLength);
    cdb[CDB_13]             = M_Byte0(allocationLength);
    if (one_seg)
    {
        cdb[CDB_14] |= BIT0;
    }
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Report Referrals", ret);
    return ret;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Start_Stop_Unit(const tDevice* M_NONNULL device,
                                                         bool                     immediate,
                                                         uint8_t                  powerConditionModifier,
                                                         uint8_t                  powerCondition,
                                                         bool                     noFlush,
                                                         bool                     loej,
                                                         bool                     start)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Start Stop Unit\n");

    cdb[CDB_OPERATION_CODE] = START_STOP_UNIT_CMD;
    if (immediate)
    {
        cdb[CDB_1] |= BIT0;
    }
    cdb[CDB_2] = RESERVED;
    cdb[CDB_3] |= C_CAST(uint8_t, powerConditionModifier& UINT8_C(0x0F));
    cdb[CDB_4] |= C_CAST(uint8_t, (powerCondition & UINT8_C(0x0F)) << 4);
    if (noFlush)
    {
        cdb[CDB_4] |= BIT2;
    }
    if (loej)
    {
        cdb[CDB_4] |= BIT1;
    }
    if (start)
    {
        cdb[CDB_4] |= BIT0;
    }
    cdb[CDB6_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN, 30);
    print_tDevice_Return_Enum(device, "Start Stop Unit", ret);
    return ret;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Synchronize_Cache_10(const tDevice* M_NONNULL device,
                                                              bool                     immediate,
                                                              uint32_t                 logicalBlockAddress,
                                                              uint8_t                  groupNumber,
                                                              uint16_t                 numberOfLogicalBlocks)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Synchronize Cache 10\n");

    cdb[CDB_OPERATION_CODE] = SYNCHRONIZE_CACHE_10;
    if (immediate)
    {
        cdb[CDB_1] |= BIT1;
    }
    cdb[CDB_2] = M_Byte3(logicalBlockAddress);
    cdb[CDB_3] = M_Byte2(logicalBlockAddress);
    cdb[CDB_4] = M_Byte1(logicalBlockAddress);
    cdb[CDB_5] = M_Byte0(logicalBlockAddress);
    cdb[CDB_6] |= C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    cdb[CDB_7]         = M_Byte1(numberOfLogicalBlocks);
    cdb[CDB_8]         = M_Byte0(numberOfLogicalBlocks);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Synchronize Cache 10", ret);
    return ret;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Synchronize_Cache_16(const tDevice* M_NONNULL device,
                                                              bool                     immediate,
                                                              uint64_t                 logicalBlockAddress,
                                                              uint8_t                  groupNumber,
                                                              uint32_t                 numberOfLogicalBlocks)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Synchronize Cache 16\n");

    cdb[CDB_OPERATION_CODE] = SYNCHRONIZE_CACHE_16_CMD;
    if (immediate)
    {
        cdb[CDB_1] |= BIT1;
    }
    cdb[CDB_2]  = M_Byte7(logicalBlockAddress);
    cdb[CDB_3]  = M_Byte6(logicalBlockAddress);
    cdb[CDB_4]  = M_Byte5(logicalBlockAddress);
    cdb[CDB_5]  = M_Byte4(logicalBlockAddress);
    cdb[CDB_6]  = M_Byte3(logicalBlockAddress);
    cdb[CDB_7]  = M_Byte2(logicalBlockAddress);
    cdb[CDB_8]  = M_Byte1(logicalBlockAddress);
    cdb[CDB_9]  = M_Byte0(logicalBlockAddress);
    cdb[CDB_10] = M_Byte3(numberOfLogicalBlocks);
    cdb[CDB_11] = M_Byte2(numberOfLogicalBlocks);
    cdb[CDB_12] = M_Byte1(numberOfLogicalBlocks);
    cdb[CDB_13] = M_Byte0(numberOfLogicalBlocks);
    cdb[CDB_14] |= C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Synchronize Cache 16", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Unmap(const tDevice* M_NONNULL device,
                                               bool                     anchor,
                                               uint8_t                  groupNumber,
                                               uint16_t                 parameterListLength,
                                               uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Unmap\n");

    cdb[CDB_OPERATION_CODE] = UNMAP_CMD;
    if (anchor)
    {
        cdb[CDB_1] |= BIT0;
    }
    cdb[CDB_2] = RESERVED;
    cdb[CDB_3] = RESERVED;
    cdb[CDB_4] = RESERVED;
    cdb[CDB_5] = RESERVED;
    cdb[CDB_6] |= C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    cdb[CDB_7]         = M_Byte1(parameterListLength);
    cdb[CDB_8]         = M_Byte0(parameterListLength);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    // send the command
    if (parameterListLength > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, parameterListLength,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Unmap", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Verify_10(const tDevice* M_NONNULL device,
                                                   uint8_t                  vrprotect,
                                                   bool                     dpo,
                                                   uint8_t                  byteCheck,
                                                   uint32_t                 logicalBlockAddress,
                                                   uint8_t                  groupNumber,
                                                   uint16_t                 verificationLength,
                                                   uint8_t* M_NULLABLE      ptrData,
                                                   uint32_t                 dataSize)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending Verify 10\n");

    cdb[CDB_OPERATION_CODE] = VERIFY10;
    cdb[CDB_1] |= C_CAST(uint8_t, (vrprotect & UINT8_C(0x07)) << 5);
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    cdb[CDB_1] |= C_CAST(uint8_t, (byteCheck & UINT8_C(0x03)) << 1);
    cdb[CDB_2] = M_Byte3(logicalBlockAddress);
    cdb[CDB_3] = M_Byte2(logicalBlockAddress);
    cdb[CDB_4] = M_Byte1(logicalBlockAddress);
    cdb[CDB_5] = M_Byte0(logicalBlockAddress);
    cdb[CDB_6] |= C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    cdb[CDB_7]         = M_Byte1(verificationLength);
    cdb[CDB_8]         = M_Byte0(verificationLength);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    // if byteCheck is set to 00b or 10b, then no data is transfered according to spec....not sure if this check should
    // be here of it should always say data out even when the transfer wont occur-TJE
    if (((byteCheck & 0x03) == 0 || (byteCheck & 0x03) == 0x02) || verificationLength == 0)
    {
        // send the command
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        // send the command
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Verify 10", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Verify_12(const tDevice* M_NONNULL device,
                                                   uint8_t                  vrprotect,
                                                   bool                     dpo,
                                                   uint8_t                  byteCheck,
                                                   uint32_t                 logicalBlockAddress,
                                                   uint8_t                  groupNumber,
                                                   uint32_t                 verificationLength,
                                                   uint8_t* M_NULLABLE      ptrData,
                                                   uint32_t                 dataSize)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending Verify 12\n");

    cdb[CDB_OPERATION_CODE] = VERIFY12;
    cdb[CDB_1] |= C_CAST(uint8_t, (vrprotect & UINT8_C(0x07)) << 5);
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    cdb[CDB_1] |= C_CAST(uint8_t, (byteCheck & UINT8_C(0x03)) << 1);
    cdb[CDB_2] = M_Byte3(logicalBlockAddress);
    cdb[CDB_3] = M_Byte2(logicalBlockAddress);
    cdb[CDB_4] = M_Byte1(logicalBlockAddress);
    cdb[CDB_5] = M_Byte0(logicalBlockAddress);
    cdb[CDB_6] = M_Byte3(verificationLength);
    cdb[CDB_7] = M_Byte2(verificationLength);
    cdb[CDB_8] = M_Byte1(verificationLength);
    cdb[CDB_9] = M_Byte0(verificationLength);
    cdb[CDB_10] |= C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    cdb[CDB12_CONTROL] = set_Control_Field(false, false, false);

    // if byteCheck is set to 00b or 10b, then no data is transfered according to spec....not sure if this check should
    // be here of it should always say data out even when the transfer wont occur-TJE
    if (((byteCheck & 0x03) == 0 || (byteCheck & 0x03) == 0x02) || verificationLength == 0)
    {
        // send the command
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        // send the command
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Verify 12", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Verify_16(const tDevice* M_NONNULL device,
                                                   uint8_t                  vrprotect,
                                                   bool                     dpo,
                                                   uint8_t                  byteCheck,
                                                   uint64_t                 logicalBlockAddress,
                                                   uint8_t                  groupNumber,
                                                   uint32_t                 verificationLength,
                                                   uint8_t* M_NULLABLE      ptrData,
                                                   uint32_t                 dataSize)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending Verify 16\n");

    cdb[CDB_OPERATION_CODE] = VERIFY16;
    cdb[CDB_1] |= C_CAST(uint8_t, (vrprotect & UINT8_C(0x07)) << 5);
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    cdb[CDB_1] |= C_CAST(uint8_t, (byteCheck & UINT8_C(0x03)) << 1);
    cdb[CDB_2]  = M_Byte7(logicalBlockAddress);
    cdb[CDB_3]  = M_Byte6(logicalBlockAddress);
    cdb[CDB_4]  = M_Byte5(logicalBlockAddress);
    cdb[CDB_5]  = M_Byte4(logicalBlockAddress);
    cdb[CDB_6]  = M_Byte3(logicalBlockAddress);
    cdb[CDB_7]  = M_Byte2(logicalBlockAddress);
    cdb[CDB_8]  = M_Byte1(logicalBlockAddress);
    cdb[CDB_9]  = M_Byte0(logicalBlockAddress);
    cdb[CDB_10] = M_Byte3(verificationLength);
    cdb[CDB_11] = M_Byte2(verificationLength);
    cdb[CDB_12] = M_Byte1(verificationLength);
    cdb[CDB_13] = M_Byte0(verificationLength);
    cdb[CDB_14] |= C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    // if byteCheck is set to 00b or 10b, then no data is transfered according to spec....not sure if this check should
    // be here of it should always say data out even when the transfer wont occur-TJE
    if (((byteCheck & 0x03) == 0 || (byteCheck & 0x03) == 0x02) || verificationLength == 0)
    {
        // send the command
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        // send the command
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Verify 16", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Verify_32(const tDevice* M_NONNULL device,
                                                   uint8_t                  vrprotect,
                                                   bool                     dpo,
                                                   uint8_t                  byteCheck,
                                                   uint64_t                 logicalBlockAddress,
                                                   uint8_t                  groupNumber,
                                                   uint32_t                 verificationLength,
                                                   uint8_t* M_NULLABLE      ptrData,
                                                   uint32_t                 dataSize,
                                                   uint32_t                 expectedInitialLogicalBlockRefTag,
                                                   uint16_t                 expectedLogicalBlockAppTag,
                                                   uint16_t                 logicalBlockAppTagMask)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_32);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending Verify 32\n");

    set_Typical_SCSI_32_CDB_Fields(cdb, VERIFY32, 0x000A, logicalBlockAddress, verificationLength,
                                   set_Control_Field(false, false, false));
    set_SCSI_32B_PI_Fields(cdb, groupNumber, vrprotect, expectedInitialLogicalBlockRefTag, expectedLogicalBlockAppTag,
                           logicalBlockAppTagMask);

    if (dpo)
    {
        cdb[CDB_10] |= BIT4;
    }
    cdb[CDB_10] |= C_CAST(uint8_t, (byteCheck & UINT8_C(0x03)) << 1);
    cdb[CDB_11] = RESERVED;

    // if byteCheck is set to 00b or 10b, then no data is transfered according to spec....not sure if this check should
    // be here of it should always say data out even when the transfer wont occur-TJE
    if (((byteCheck & 0x03) == 0 || (byteCheck & 0x03) == 0x02) || verificationLength == 0)
    {
        // send the command
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        // send the command
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, dataSize,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Verify 32", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_6(const tDevice* M_NONNULL device,
                                                 uint32_t                 logicalBlockAddress,
                                                 uint8_t                  transferLengthBlocks,
                                                 uint8_t* M_NONNULL       ptrData,
                                                 uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);

    if (ptrData == M_NULLPTR && transferLengthBlocks == 0)
    {
        // In write 6, transferlengthBlocks is zero, then we are reading 256 sectors of data, so we need to say this is
        // a bad parameter combination!!!
        return BAD_PARAMETER;
    }

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Write 6\n");

    set_Typical_SCSI_6B_CDB_Fields(cdb, WRITE6, logicalBlockAddress, transferLengthBlocks,
                                   set_Control_Field(false, false, false));

    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                        XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Write 6", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_10(const tDevice* M_NONNULL device,
                                                  uint8_t                  wrprotect,
                                                  bool                     dpo,
                                                  bool                     fua,
                                                  uint32_t                 logicalBlockAddress,
                                                  uint8_t                  groupNumber,
                                                  uint16_t                 transferLengthBlocks,
                                                  uint8_t* M_NULLABLE      ptrData,
                                                  uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Write 10\n");

    set_Typical_SCSI_10B_CDB_Fields(cdb, WRITE10, NO_SERVICE_ACTION, logicalBlockAddress, transferLengthBlocks,
                                    set_Control_Field(false, false, false));

    cdb[CDB_1] = GET_PROTECT_VAL(wrprotect);
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (fua)
    {
        cdb[CDB_1] |= BIT3;
    }
    cdb[CDB_6] = GET_GROUP_CODE(groupNumber);

    // send the command
    if (transferLengthBlocks > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Write 10", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_12(const tDevice* M_NONNULL device,
                                                  uint8_t                  wrprotect,
                                                  bool                     dpo,
                                                  bool                     fua,
                                                  uint32_t                 logicalBlockAddress,
                                                  uint8_t                  groupNumber,
                                                  uint32_t                 transferLengthBlocks,
                                                  uint8_t* M_NULLABLE      ptrData,
                                                  uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Write 12\n");

    set_Typical_SCSI_12B_CDB_Fields(cdb, WRITE12, NO_SERVICE_ACTION, logicalBlockAddress, transferLengthBlocks,
                                    set_Control_Field(false, false, false));

    cdb[CDB_1] = GET_PROTECT_VAL(wrprotect);
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (fua)
    {
        cdb[CDB_1] |= BIT3;
    }
    cdb[CDB_10] = GET_GROUP_CODE(groupNumber);

    // send the command
    if (transferLengthBlocks > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Write 12", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_16(const tDevice* M_NONNULL device,
                                                  uint8_t                  wrprotect,
                                                  bool                     dpo,
                                                  bool                     fua,
                                                  uint64_t                 logicalBlockAddress,
                                                  uint8_t                  groupNumber,
                                                  uint32_t                 transferLengthBlocks,
                                                  uint8_t* M_NULLABLE      ptrData,
                                                  uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Write 16\n");

    set_Typical_SCSI_16B_CDB_Fields_64Bit_LBA(cdb, WRITE16, NO_SERVICE_ACTION, logicalBlockAddress,
                                              transferLengthBlocks, set_Control_Field(false, false, false));

    cdb[CDB_1] = GET_PROTECT_VAL(wrprotect);
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (fua)
    {
        cdb[CDB_1] |= BIT3;
    }
    cdb[CDB_14] = GET_GROUP_CODE(groupNumber);

    // send the command
    if (transferLengthBlocks > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Write 16", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_32(const tDevice* M_NONNULL device,
                                                  uint8_t                  wrprotect,
                                                  bool                     dpo,
                                                  bool                     fua,
                                                  uint64_t                 logicalBlockAddress,
                                                  uint8_t                  groupNumber,
                                                  uint32_t                 transferLengthBlocks,
                                                  uint8_t* M_NULLABLE      ptrData,
                                                  uint32_t                 expectedInitialLogicalBlockRefTag,
                                                  uint16_t                 expectedLogicalBlockAppTag,
                                                  uint16_t                 logicalBlockAppTagMask,
                                                  uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_32);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending Write 32\n");

    set_Typical_SCSI_32_CDB_Fields(cdb, WRITE32, 0x000B, logicalBlockAddress, transferLengthBlocks,
                                   set_Control_Field(false, false, false));
    set_SCSI_32B_PI_Fields(cdb, groupNumber, wrprotect, expectedInitialLogicalBlockRefTag, expectedLogicalBlockAppTag,
                           logicalBlockAppTagMask);

    if (dpo)
    {
        cdb[CDB_10] |= BIT4;
    }
    if (fua)
    {
        cdb[CDB_10] |= BIT3;
    }
    cdb[CDB_11] = RESERVED;

    // send the command
    if (transferLengthBlocks > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Write 32", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_And_Verify_10(const tDevice* M_NONNULL device,
                                                             uint8_t                  wrprotect,
                                                             bool                     dpo,
                                                             uint8_t                  byteCheck,
                                                             uint32_t                 logicalBlockAddress,
                                                             uint8_t                  groupNumber,
                                                             uint16_t                 transferLengthBlocks,
                                                             uint8_t* M_NULLABLE      ptrData,
                                                             uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Write and Verify 10\n");

    set_Typical_SCSI_10B_CDB_Fields(cdb, WRITE_AND_VERIFY_10, NO_SERVICE_ACTION, logicalBlockAddress,
                                    transferLengthBlocks, set_Control_Field(false, false, false));

    cdb[CDB_1] = GET_PROTECT_VAL(wrprotect);
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    cdb[CDB_1] |= C_CAST(uint8_t, (byteCheck & UINT8_C(0x03)) << 1);
    cdb[CDB_6] = GET_GROUP_CODE(groupNumber);

    // send the command
    if (transferLengthBytes > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Write and Verify 10", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_And_Verify_12(const tDevice* M_NONNULL device,
                                                             uint8_t                  wrprotect,
                                                             bool                     dpo,
                                                             uint8_t                  byteCheck,
                                                             uint32_t                 logicalBlockAddress,
                                                             uint8_t                  groupNumber,
                                                             uint32_t                 transferLengthBlocks,
                                                             uint8_t* M_NULLABLE      ptrData,
                                                             uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_12);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Write and Verify 12\n");

    set_Typical_SCSI_12B_CDB_Fields(cdb, WRITE_AND_VERIFY_12, NO_SERVICE_ACTION, logicalBlockAddress,
                                    transferLengthBlocks, set_Control_Field(false, false, false));

    cdb[CDB_1] = GET_PROTECT_VAL(wrprotect);
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    cdb[CDB_1] |= C_CAST(uint8_t, (byteCheck & UINT8_C(0x03)) << 1);
    cdb[CDB_10] = GET_GROUP_CODE(groupNumber);

    // send the command
    if (transferLengthBytes > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Write and Verify 12", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_And_Verify_16(const tDevice* M_NONNULL device,
                                                             uint8_t                  wrprotect,
                                                             bool                     dpo,
                                                             uint8_t                  byteCheck,
                                                             uint64_t                 logicalBlockAddress,
                                                             uint8_t                  groupNumber,
                                                             uint32_t                 transferLengthBlocks,
                                                             uint8_t* M_NULLABLE      ptrData,
                                                             uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Write and Verify 16\n");

    set_Typical_SCSI_16B_CDB_Fields_64Bit_LBA(cdb, WRITE_AND_VERIFY_16, NO_SERVICE_ACTION, logicalBlockAddress,
                                              transferLengthBlocks, set_Control_Field(false, false, false));

    cdb[CDB_1] = GET_PROTECT_VAL(wrprotect);
    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    cdb[CDB_1] |= C_CAST(uint8_t, (byteCheck & UINT8_C(0x03)) << 1);
    cdb[CDB_14] |= GET_GROUP_CODE(groupNumber);

    // send the command
    if (transferLengthBytes > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Write and Verify 16", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_And_Verify_32(const tDevice* M_NONNULL device,
                                                             uint8_t                  wrprotect,
                                                             bool                     dpo,
                                                             uint8_t                  byteCheck,
                                                             uint64_t                 logicalBlockAddress,
                                                             uint8_t                  groupNumber,
                                                             uint32_t                 transferLengthBlocks,
                                                             uint8_t* M_NULLABLE      ptrData,
                                                             uint32_t                 expectedInitialLogicalBlockRefTag,
                                                             uint16_t                 expectedLogicalBlockAppTag,
                                                             uint16_t                 logicalBlockAppTagMask,
                                                             uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_32);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending Write and Verify 32\n");

    set_Typical_SCSI_32_CDB_Fields(cdb, WRITE_AND_VERIFY_32, 0x000C, logicalBlockAddress, transferLengthBlocks,
                                   set_Control_Field(false, false, false));
    set_SCSI_32B_PI_Fields(cdb, groupNumber, wrprotect, expectedInitialLogicalBlockRefTag, expectedLogicalBlockAppTag,
                           logicalBlockAppTagMask);

    if (dpo)
    {
        cdb[CDB_10] |= BIT4;
    }
    cdb[CDB_10] |= C_CAST(uint8_t, (byteCheck & UINT8_C(0x03)) << 1);
    cdb[CDB_11] = RESERVED;

    // send the command
    if (transferLengthBytes > 0)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Write and Verify 32", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_Long_10(const tDevice* M_NONNULL device,
                                                       bool                     correctionDisabled,
                                                       bool                     writeUncorrectable,
                                                       bool                     physicalBlock,
                                                       uint32_t                 logicalBlockAddress,
                                                       uint16_t                 byteTransferLength,
                                                       uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Write Long 10\n");

    set_Typical_SCSI_10B_CDB_Fields(cdb, WRITE_LONG_10_CMD, NO_SERVICE_ACTION, logicalBlockAddress, byteTransferLength,
                                    set_Control_Field(false, false, false));

    if (correctionDisabled)
    {
        cdb[CDB_1] |= BIT7;
    }
    if (writeUncorrectable)
    {
        cdb[CDB_1] |= BIT6;
    }
    if (physicalBlock)
    {
        cdb[CDB_1] |= BIT5;
    }
    cdb[CDB_6] = RESERVED;

    // send the command
    if (ptrData)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, byteTransferLength,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Write Long 10", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_Long_16(const tDevice* M_NONNULL device,
                                                       bool                     correctionDisabled,
                                                       bool                     writeUncorrectable,
                                                       bool                     physicalBlock,
                                                       uint64_t                 logicalBlockAddress,
                                                       uint16_t                 byteTransferLength,
                                                       uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Write Long 16\n");

    set_Typical_SCSI_16B_CDB_Fields_64Bit_LBA(cdb, WRITE_LONG_16_CMD, 0x11, logicalBlockAddress, byteTransferLength,
                                              set_Control_Field(false, false, false));

    if (correctionDisabled)
    {
        cdb[CDB_1] |= BIT7;
    }
    if (writeUncorrectable)
    {
        cdb[CDB_1] |= BIT6;
    }
    if (physicalBlock)
    {
        cdb[CDB_1] |= BIT5;
    }
    cdb[CDB_14] = RESERVED;

    // send the command
    if (ptrData)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, byteTransferLength,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Write Long 16", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_Same_10(const tDevice* M_NONNULL device,
                                                       uint8_t                  wrprotect,
                                                       bool                     anchor,
                                                       bool                     unmap,
                                                       uint32_t                 logicalBlockAddress,
                                                       uint8_t                  groupNumber,
                                                       uint16_t                 numberOfLogicalBlocks,
                                                       uint8_t* M_NULLABLE      ptrData,
                                                       uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    uint32_t timeout = UINT32_C(0);
    if (os_Is_Infinite_Timeout_Supported())
    {
        timeout = INFINITE_TIMEOUT_VALUE;
    }
    else
    {
        timeout = MAX_CMD_TIMEOUT_SECONDS;
    }

    if (ptrData == M_NULLPTR) // write Same 10 requires a data transfer
    {
        return BAD_PARAMETER;
    }

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Write Same 10\n");

    set_Typical_SCSI_10B_CDB_Fields(cdb, WRITE_SAME_10_CMD, NO_SERVICE_ACTION, logicalBlockAddress,
                                    numberOfLogicalBlocks, set_Control_Field(false, false, false));
    cdb[CDB_1] |= GET_PROTECT_VAL(wrprotect);
    if (anchor)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (unmap)
    {
        cdb[CDB_1] |= BIT3;
    }
    cdb[CDB_6] = GET_GROUP_CODE(groupNumber);

    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                        XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        timeout);
    print_tDevice_Return_Enum(device, "Write Same 10", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_Same_16(const tDevice* M_NONNULL device,
                                                       uint8_t                  wrprotect,
                                                       bool                     anchor,
                                                       bool                     unmap,
                                                       bool                     noDataOut,
                                                       uint64_t                 logicalBlockAddress,
                                                       uint8_t                  groupNumber,
                                                       uint32_t                 numberOfLogicalBlocks,
                                                       uint8_t* M_NULLABLE      ptrData,
                                                       uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    uint32_t timeout = UINT32_C(0);
    if (os_Is_Infinite_Timeout_Supported())
    {
        timeout = INFINITE_TIMEOUT_VALUE;
    }
    else
    {
        timeout = MAX_CMD_TIMEOUT_SECONDS;
    }

    if (ptrData == M_NULLPTR && !noDataOut)
    {
        return BAD_PARAMETER;
    }

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Write Same 16\n");

    set_Typical_SCSI_16B_CDB_Fields_64Bit_LBA(cdb, WRITE_SAME_16_CMD, NO_SERVICE_ACTION, logicalBlockAddress,
                                              numberOfLogicalBlocks, set_Control_Field(false, false, false));

    cdb[CDB_1] |= GET_PROTECT_VAL(wrprotect);
    if (anchor)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (unmap)
    {
        cdb[CDB_1] |= BIT3;
    }
    if (noDataOut)
    {
        cdb[CDB_1] |= BIT0;
    }
    cdb[CDB_14] = GET_GROUP_CODE(groupNumber);

    if (noDataOut)
    {
        // send the command
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN, timeout);
    }
    else
    {
        // send the command
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, timeout);
    }
    print_tDevice_Return_Enum(device, "Write Same 16", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Write_Same_32(const tDevice* M_NONNULL device,
                                                       uint8_t                  wrprotect,
                                                       bool                     anchor,
                                                       bool                     unmap,
                                                       bool                     noDataOut,
                                                       uint64_t                 logicalBlockAddress,
                                                       uint8_t                  groupNumber,
                                                       uint32_t                 numberOfLogicalBlocks,
                                                       uint8_t* M_NULLABLE      ptrData,
                                                       uint32_t                 expectedInitialLogicalBlockRefTag,
                                                       uint16_t                 expectedLogicalBlockAppTag,
                                                       uint16_t                 logicalBlockAppTagMask,
                                                       uint32_t                 transferLengthBytes)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_32);

    uint32_t timeout = UINT32_C(0);
    if (os_Is_Infinite_Timeout_Supported())
    {
        timeout = INFINITE_TIMEOUT_VALUE;
    }
    else
    {
        timeout = MAX_CMD_TIMEOUT_SECONDS;
    }

    if (ptrData == M_NULLPTR && !noDataOut)
    {
        return BAD_PARAMETER;
    }

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Write Same 32\n");

    set_Typical_SCSI_32_CDB_Fields(cdb, WRITE_SAME_32_CMD, 0x000D, logicalBlockAddress, numberOfLogicalBlocks,
                                   set_Control_Field(false, false, false));
    set_SCSI_32B_PI_Fields(cdb, groupNumber, wrprotect, expectedInitialLogicalBlockRefTag, expectedLogicalBlockAppTag,
                           logicalBlockAppTagMask);

    if (anchor)
    {
        cdb[CDB_10] |= BIT4;
    }
    if (unmap)
    {
        cdb[CDB_10] |= BIT3;
    }
    if (noDataOut)
    {
        cdb[CDB_10] |= BIT0;
    }
    cdb[CDB_11] = RESERVED;

    if (!noDataOut)
    {
        // send the command
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, transferLengthBytes,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, timeout);
    }
    else
    {
        // send the command
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN, timeout);
    }
    print_tDevice_Return_Enum(device, "Write Same 32", ret);
    return ret;
}

//-----------------------------------------------------------------------------
//
//  scsi_xd_write_read_10()
//
//! \brief   Description:  Send a SCSI XD Write Read 10 command
//
//  Entry:
//!   \param tDevice - pointer to the device structure
//!   \param wrprotect - the wrprotect field. Only bits2:0 are valid
//!   \param dpo - set the dpo bit
//!   \param fua - set the fua bit
//!   \param disableWrite - set the disable write bit
//!   \param xoprinfo - set the xorpinfo bit
//!   \param logicalBlockAddress - LBA
//!   \param groupNumber - the groupNumber field. only bits 4:0 are valid
//!   \param transferLength - the length of the data to read/write/transfer. Buffers must be this big
//!   \param ptrDataOut - pointer to the data out buffer. Must be non-M_NULLPTR
//!   \param ptrDataIn - pointer to the data in buffer. Must be non-M_NULLPTR
//!
//  Exit:
//!   \return SUCCESS = pass, !SUCCESS = something when wrong
//
//-----------------------------------------------------------------------------
// eReturnValues scsi_xd_Write_Read_10(const tDevice *device, uint8_t wrprotect, bool dpo, bool fua, bool disableWrite,
// bool xoprinfo, uint32_t logicalBlockAddress, uint8_t groupNumber, uint16_t transferLength, uint8_t *ptrDataOut,
// uint8_t *ptrDataIn)
//{
//    eReturnValues ret = FAILURE;
//    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);
//    ScsiIoCtx scsiIoCtx;
//    safe_memset(&scsiIoCtx, sizeof(ScsiIoCtx), 0, sizeof(ScsiIoCtx));
//
//    if (ptrDataOut == M_NULLPTR || ptrDataIn == M_NULLPTR)
//    {
//        return BAD_PARAMETER;
//    }
//
//    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES,
//                                "Sending SCSI XD Write Read 10\n");
//
//    cdb[CDB_OPERATION_CODE] = XDWRITEREAD_10;
//    cdb[CDB_1] |= C_CAST(uint8_t, (wrprotect & UINT8_C(0x07)) << 5);
//    if (dpo == true)
//    {
//        cdb[CDB_1] |= BIT4;
//    }
//    if (fua == true)
//    {
//        cdb[CDB_1] |= BIT3;
//    }
//    if (disableWrite == true)
//    {
//        cdb[CDB_1] |= BIT2;
//    }
//    if (xoprinfo == true)
//    {
//        cdb[CDB_1] |= BIT0;
//    }
//    cdb[CDB_2] = C_CAST(uint8_t, logicalBlockAddress >> 24);
//    cdb[CDB_3] = C_CAST(uint8_t, logicalBlockAddress >> 16);
//    cdb[CDB_4] = C_CAST(uint8_t, logicalBlockAddress >> 8);
//    cdb[CDB_5] = C_CAST(uint8_t, logicalBlockAddress);
//    cdb[CDB_6] = C_CAST(uint8_t, groupNumber & UINT8_C(0x1F));
//    cdb[CDB_7] = C_CAST(uint8_t, transferLength >> 8);
//    cdb[CDB_8] = C_CAST(uint8_t, transferLength);
//    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);
//
//    // Set up the CTX
//    scsiIoCtx.device = device;
//    scsiIoCtx.psense = device->drive_info.lastCommandSenseData;
//    scsiIoCtx.senseDataSize = SPC3_SENSE_LEN;
//    safe_memcpy(&scsiIoCtx.cdb[CDB_OPERATION_CODE], SCSI_IO_CTX_MAX_CDB_LEN, &cdb[CDB_OPERATION_CODE], CDB_LEN_10);
//    scsiIoCtx.cdbLength = CDB_LEN_10;
//    scsiIoCtx.direction = XFER_DATA_OUT_IN;
//    //set the buffer info in the bidirectional command structure
//    scsiIoCtx.biDirectionalBuffers.dataInBuffer = ptrDataIn;
//    scsiIoCtx.biDirectionalBuffers.dataInBufferSize = transferLength * get_Device_BlockSize(device);
//    scsiIoCtx.biDirectionalBuffers.dataOutBuffer = ptrDataOut;
//    scsiIoCtx.biDirectionalBuffers.dataOutBufferSize = transferLength * get_Device_BlockSize(device);
//    scsiIoCtx.verbose = 0;
//
//    //while this command is all typed up the lower level windows or linux passthrough code needs some work before this
//    command is actually ready to be used return NOT_SUPPORTED; ret = send_IO(&scsiIoCtx);
//    get_Sense_Key_ACQ_ACSQ(device->drive_info.lastCommandSenseData, &scsiIoCtx.returnStatus.senseKey,
//    &scsiIoCtx.returnStatus.asc, &scsiIoCtx.returnStatus.ascq); ret =
//    check_Sense_Key_ACQ_And_ACSQ(scsiIoCtx.returnStatus.senseKey, scsiIoCtx.returnStatus.asc,
//    scsiIoCtx.returnStatus.ascq); print_Return_Enum("XD Write Read 10", ret);
//
//    return ret;
//}
//
//-----------------------------------------------------------------------------
//
//  scsi_xd_write_read_32()
//
//! \brief   Description:  Send a SCSI XD Write Read 32 command
//
//  Entry:
//!   \param tDevice - pointer to the device structure
//!   \param wrprotect - the wrprotect field. Only bits2:0 are valid
//!   \param dpo - set the dpo bit
//!   \param fua - set the fua bit
//!   \param disableWrite - set the disable write bit
//!   \param xoprinfo - set the xorpinfo bit
//!   \param logicalBlockAddress - LBA
//!   \param groupNumber - the groupNumber field. only bits 4:0 are valid
//!   \param transferLength - the length of the data to read/write/transfer. Buffers must be this big
//!   \param ptrDataOut - pointer to the data out buffer. Must be non-M_NULLPTR
//!   \param ptrDataIn - pointer to the data in buffer. Must be non-M_NULLPTR
//!
//  Exit:
//!   \return SUCCESS = pass, !SUCCESS = something when wrong
//
//-----------------------------------------------------------------------------
// eReturnValues scsi_xd_Write_Read_32(const tDevice *device, uint8_t wrprotect, bool dpo, bool fua, bool disableWrite,
// bool xoprinfo, uint64_t logicalBlockAddress, uint8_t groupNumber, uint32_t transferLength, uint8_t *ptrDataOut,
// uint8_t *ptrDataIn)
//{
//    eReturnValues ret = FAILURE;
//    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_32);
//    ScsiIoCtx scsiIoCtx;
//    safe_memset(&scsiIoCtx, sizeof(ScsiIoCtx), 0, sizeof(ScsiIoCtx));
//
//    if (ptrDataOut == M_NULLPTR || ptrDataIn == M_NULLPTR)
//    {
//        return BAD_PARAMETER;
//    }
//
//    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES,
//                                "Sending SCSI XD Write Read 32\n");
//
//    cdb[CDB_OPERATION_CODE] = XDWRITEREAD_32;
//    cdb[CDB32_CONTROL] = set_Control_Field(false, false, false);
//    cdb[CDB_2] = RESERVED;
//    cdb[CDB_3] = RESERVED;
//    cdb[CDB_4] = RESERVED;
//    cdb[CDB_5] = RESERVED;
//    cdb[CDB_6] = C_CAST(uint8_t, groupNumber & UINT8_C(0x1F));
//    cdb[CDB_7] = 0x18;//additional CDB length
//    cdb[CDB_8] = 0x00;//service action MSB
//    cdb[CDB_9] = 0x07;//service action LSB
//    cdb[CDB_10] |= C_CAST(uint8_t, (wrprotect & UINT8_C(0x07)) << 5);
//    if (dpo == true)
//    {
//        cdb[CDB_10] |= BIT4;
//    }
//    if (fua == true)
//    {
//        cdb[CDB_10] |= BIT3;
//    }
//    if (disableWrite == true)
//    {
//        cdb[CDB_10] |= BIT2;
//    }
//    if (xoprinfo == true)
//    {
//        cdb[CDB_10] |= BIT0;
//    }
//    cdb[CDB_11] = RESERVED;
//    cdb[CDB_12] = C_CAST(uint8_t, logicalBlockAddress >> 56);
//    cdb[CDB_13] = C_CAST(uint8_t, logicalBlockAddress >> 48);
//    cdb[CDB_14] = C_CAST(uint8_t, logicalBlockAddress >> 40);
//    cdb[CDB_15] = C_CAST(uint8_t, logicalBlockAddress >> 32);
//    cdb[CDB_16] = C_CAST(uint8_t, logicalBlockAddress >> 24);
//    cdb[CDB_17] = C_CAST(uint8_t, logicalBlockAddress >> 16);
//    cdb[CDB_18] = C_CAST(uint8_t, logicalBlockAddress >> 8);
//    cdb[CDB_19] = C_CAST(uint8_t, logicalBlockAddress);
//    cdb[CDB_20] = RESERVED;
//    cdb[CDB_21] = RESERVED;
//    cdb[CDB_22] = RESERVED;
//    cdb[CDB_23] = RESERVED;
//    cdb[CDB_24] = RESERVED;
//    cdb[CDB_25] = RESERVED;
//    cdb[CDB_26] = RESERVED;
//    cdb[CDB_27] = RESERVED;
//    cdb[CDB_28] = C_CAST(uint8_t, transferLength >> 24);
//    cdb[CDB_29] = C_CAST(uint8_t, transferLength >> 16);
//    cdb[CDB_30] = C_CAST(uint8_t, transferLength >> 8);
//    cdb[CDB_31] = C_CAST(uint8_t, transferLength);
//
//    // Set up the CTX
//    scsiIoCtx.device = device;
//    scsiIoCtx.psense = device->drive_info.lastCommandSenseData;
//    scsiIoCtx.senseDataSize = SPC3_SENSE_LEN;
//    safe_memcpy(&scsiIoCtx.cdb[CDB_OPERATION_CODE], SCSI_IO_CTX_MAX_CDB_LEN, &cdb[CDB_OPERATION_CODE], CDB_LEN_32);
//    scsiIoCtx.cdbLength = CDB_LEN_32;
//    scsiIoCtx.direction = XFER_DATA_OUT_IN;
//    //set the buffer info in the bidirectional command structure
//    scsiIoCtx.biDirectionalBuffers.dataInBuffer = ptrDataIn;
//    scsiIoCtx.biDirectionalBuffers.dataInBufferSize = transferLength * get_Device_BlockSize(device);
//    scsiIoCtx.biDirectionalBuffers.dataOutBuffer = ptrDataOut;
//    scsiIoCtx.biDirectionalBuffers.dataOutBufferSize = transferLength * get_Device_BlockSize(device);
//    scsiIoCtx.verbose = 0;
//
//    //while this command is all typed up the lower level windows or linux passthrough code needs some work before this
//    command is actually ready to be used return NOT_SUPPORTED; ret = send_IO(&scsiIoCtx);
//    get_Sense_Key_ACQ_ACSQ(device->drive_info.lastCommandSenseData, &scsiIoCtx.returnStatus.senseKey,
//    &scsiIoCtx.returnStatus.asc, &scsiIoCtx.returnStatus.ascq); ret =
//    check_Sense_Key_ACQ_And_ACSQ(scsiIoCtx.returnStatus.senseKey, scsiIoCtx.returnStatus.asc,
//    scsiIoCtx.returnStatus.ascq); print_Return_Enum("XD Write Read 32", ret);
//
//    return ret;
//}

OPENSEA_TRANSPORT_API eReturnValues scsi_xp_Write_10(const tDevice* M_NONNULL device,
                                                     bool                     dpo,
                                                     bool                     fua,
                                                     bool                     xoprinfo,
                                                     uint32_t                 logicalBlockAddress,
                                                     uint8_t                  groupNumber,
                                                     uint16_t                 transferLength,
                                                     uint8_t* M_NONNULL       ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);

    if (!ptrData)
    {
        return BAD_PARAMETER;
    }

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI XP Write 10\n");

    set_Typical_SCSI_10B_CDB_Fields(cdb, XPWRITE_10, NO_SERVICE_ACTION, logicalBlockAddress, transferLength,
                                    set_Control_Field(false, false, false));

    if (dpo)
    {
        cdb[CDB_1] |= BIT4;
    }
    if (fua)
    {
        cdb[CDB_1] |= BIT3;
    }
    if (xoprinfo)
    {
        cdb[CDB_1] |= BIT0;
    }
    cdb[CDB_6] = GET_GROUP_CODE(groupNumber);

    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData,
                        transferLength * get_Device_BlockSize(device), XFER_DATA_OUT,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Write XD Write 10", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_xp_Write_32(const tDevice* M_NONNULL device,
                                                     bool                     dpo,
                                                     bool                     fua,
                                                     bool                     xoprinfo,
                                                     uint64_t                 logicalBlockAddress,
                                                     uint8_t                  groupNumber,
                                                     uint32_t                 transferLength,
                                                     uint8_t* M_NONNULL       ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_32);

    if (!ptrData)
    {
        return BAD_PARAMETER;
    }

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI XP Write 32\n");

    set_Typical_SCSI_32_CDB_Fields(cdb, XPWRITE_32, 0x0006, logicalBlockAddress, transferLength,
                                   set_Control_Field(false, false, false));
    set_SCSI_32B_PI_Fields(cdb, groupNumber, 0, 0, 0, 0);

    cdb[CDB_6] = C_CAST(uint8_t, groupNumber& UINT8_C(0x1F));
    if (dpo)
    {
        cdb[CDB_10] |= BIT4;
    }
    if (fua)
    {
        cdb[CDB_10] |= BIT3;
    }
    if (xoprinfo)
    {
        cdb[CDB_10] |= BIT0;
    }

    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData,
                        transferLength * get_Device_BlockSize(device), XFER_DATA_OUT,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "XP Write 32", ret);
    return ret;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Zone_Management_Out_Std_Format_CDB(const tDevice* device,
                                                                            eZMAction      action,
                                                                            uint64_t       zoneID,
                                                                            uint16_t       zoneCount,
                                                                            bool           all,
                                                                            uint16_t       commandSPecific_10_11,
                                                                            uint8_t        cmdSpecificBits1,
                                                                            uint8_t        actionSpecific14) // 94h
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    switch (action)
    {
    case ZM_ACTION_CLOSE_ZONE:
    case ZM_ACTION_FINISH_ZONE:
    case ZM_ACTION_OPEN_ZONE:
    case ZM_ACTION_RESET_WRITE_POINTERS:
    case ZM_ACTION_SEQUENTIALIZE_ZONE:
        break;
    default: // Need to add new zm actions as they are defined in the spec
        return BAD_PARAMETER;
    }

    // strip invalid bits from cmdspecific fields to avoid collision issues later
    cmdSpecificBits1 &= UINT8_C(0xE0); // remove bits 4:0 as these are the action field
    M_CLEAR_BIT8(actionSpecific14, 0); // remove possible collision with all bit

    cdb[CDB_OPERATION_CODE] = ZONE_MANAGEMENT_OUT;
    // set the service action
    cdb[CDB_1] = C_CAST(uint8_t, action) | cmdSpecificBits1;
    // set lba field
    cdb[CDB_2]  = M_Byte7(zoneID);
    cdb[CDB_3]  = M_Byte6(zoneID);
    cdb[CDB_4]  = M_Byte5(zoneID);
    cdb[CDB_5]  = M_Byte4(zoneID);
    cdb[CDB_6]  = M_Byte3(zoneID);
    cdb[CDB_7]  = M_Byte2(zoneID);
    cdb[CDB_8]  = M_Byte1(zoneID);
    cdb[CDB_9]  = M_Byte0(zoneID);
    cdb[CDB_10] = M_Byte1(commandSPecific_10_11);
    cdb[CDB_11] = M_Byte0(commandSPecific_10_11);
    cdb[CDB_12] = M_Byte1(zoneCount);
    cdb[CDB_13] = M_Byte0(zoneCount);
    // action specific
    cdb[CDB_14] = actionSpecific14;
    if (all)
    {
        cdb[CDB_14] |= all;
    }
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Zone Management Out\n");
    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Zone Management Out", ret);
    return ret;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Close_Zone(const tDevice* M_NONNULL device,
                                                    bool                     all,
                                                    uint64_t                 zoneID,
                                                    uint16_t                 zoneCount)
{
    if (all)
    {
        return scsi_Zone_Management_Out_Std_Format_CDB(device, ZM_ACTION_CLOSE_ZONE, 0, 0, true, 0, 0, 0);
    }
    else
    {
        return scsi_Zone_Management_Out_Std_Format_CDB(device, ZM_ACTION_CLOSE_ZONE, zoneID, zoneCount, false, 0, 0, 0);
    }
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Finish_Zone(const tDevice* M_NONNULL device,
                                                     bool                     all,
                                                     uint64_t                 zoneID,
                                                     uint16_t                 zoneCount)
{
    if (all)
    {
        return scsi_Zone_Management_Out_Std_Format_CDB(device, ZM_ACTION_FINISH_ZONE, 0, 0, true, 0, 0, 0);
    }
    else
    {
        return scsi_Zone_Management_Out_Std_Format_CDB(device, ZM_ACTION_FINISH_ZONE, zoneID, zoneCount, false, 0, 0,
                                                       0);
    }
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Open_Zone(const tDevice* M_NONNULL device,
                                                   bool                     all,
                                                   uint64_t                 zoneID,
                                                   uint16_t                 zoneCount)
{
    if (all)
    {
        return scsi_Zone_Management_Out_Std_Format_CDB(device, ZM_ACTION_OPEN_ZONE, 0, 0, true, 0, 0, 0);
    }
    else
    {
        return scsi_Zone_Management_Out_Std_Format_CDB(device, ZM_ACTION_OPEN_ZONE, zoneID, zoneCount, false, 0, 0, 0);
    }
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Reset_Write_Pointers(const tDevice* M_NONNULL device,
                                                              bool                     all,
                                                              uint64_t                 zoneID,
                                                              uint16_t                 zoneCount)
{
    if (all)
    {
        return scsi_Zone_Management_Out_Std_Format_CDB(device, ZM_ACTION_RESET_WRITE_POINTERS, 0, 0, true, 0, 0, 0);
    }
    else
    {
        return scsi_Zone_Management_Out_Std_Format_CDB(device, ZM_ACTION_RESET_WRITE_POINTERS, zoneID, zoneCount, false, 0, 0, 0);
    }
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Sequentialize_Zone(const tDevice* M_NONNULL device,
                                                            bool                     all,
                                                            uint64_t                 zoneID,
                                                            uint16_t                 zoneCount)
{
    if (all)
    {
        return scsi_Zone_Management_Out_Std_Format_CDB(device, ZM_ACTION_SEQUENTIALIZE_ZONE, 0, 0, true, 0, 0, 0);
    }
    else
    {
        return scsi_Zone_Management_Out_Std_Format_CDB(device, ZM_ACTION_SEQUENTIALIZE_ZONE, zoneID, zoneCount, false,
                                                       0, 0, 0);
    }
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Zone_Management_In_Report(const tDevice* M_NONNULL device,
                                                                   eZMAction                action,
                                                                   uint8_t                  actionSpecific1,
                                                                   uint64_t                 location,
                                                                   bool                     partial,
                                                                   uint8_t                  reportingOptions,
                                                                   uint32_t                 allocationLength,
                                                                   uint8_t* M_NULLABLE      ptrData) // 95h
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);
    eDataTransferDirection dataDir = XFER_NO_DATA;

    switch (action)
    {
    case ZM_ACTION_REPORT_ZONES:
    case ZM_ACTION_REPORT_REALMS:
    case ZM_ACTION_REPORT_ZONE_DOMAINS:
        dataDir = XFER_DATA_IN;
        break;
        // zone activate and zone query are below
    default: // Need to add new zm actions as they are defined in the spec
        return BAD_PARAMETER;
    }

    if (dataDir == XFER_NO_DATA)
    {
        allocationLength = 0;
    }

    actionSpecific1 &= UINT8_C(0xE0);  // remove bits 4:0 as these are the service action
    reportingOptions &= UINT8_C(0x3F); // remove bits 7&6 since those are partial and reserved

    cdb[CDB_OPERATION_CODE] = ZONE_MANAGEMENT_IN;
    // set the service action
    cdb[CDB_1] = C_CAST(uint8_t, action) | actionSpecific1;
    // set lba field
    cdb[CDB_2] = M_Byte7(location);
    cdb[CDB_3] = M_Byte6(location);
    cdb[CDB_4] = M_Byte5(location);
    cdb[CDB_5] = M_Byte4(location);
    cdb[CDB_6] = M_Byte3(location);
    cdb[CDB_7] = M_Byte2(location);
    cdb[CDB_8] = M_Byte1(location);
    cdb[CDB_9] = M_Byte0(location);
    // allocation length
    cdb[CDB_10] = M_Byte3(allocationLength);
    cdb[CDB_11] = M_Byte2(allocationLength);
    cdb[CDB_12] = M_Byte1(allocationLength);
    cdb[CDB_13] = M_Byte0(allocationLength);
    // action specific
    cdb[CDB_14] = reportingOptions;
    if (partial)
    {
        cdb[CDB_14] |= BIT7;
    }
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Zone Management In\n");
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
    }
    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength, dataDir,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Zone Management In", ret);
    return ret;
}

// for zone activate and zone query commands
OPENSEA_TRANSPORT_API eReturnValues scsi_Zone_Management_In_ZD(const tDevice*     device,
                                                               eZMAction          action,
                                                               bool               all,
                                                               uint64_t           zoneID,
                                                               uint16_t           numberOfZones,
                                                               uint8_t            otherZoneDomainID,
                                                               uint16_t           allocationLength,
                                                               uint8_t* M_NONNULL ptrData) // 95h
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);
    eDataTransferDirection dataDir = XFER_NO_DATA;

    switch (action)
    {
    case ZM_ACTION_ZONE_ACTIVATE:
    case ZM_ACTION_ZONE_QUERY:
        dataDir = XFER_DATA_IN;
        break;
    default: // Need to add new zm actions as they are defined in the spec
        return BAD_PARAMETER;
    }

    if (dataDir == XFER_NO_DATA)
    {
        allocationLength = 0;
    }

    cdb[CDB_OPERATION_CODE] = ZONE_MANAGEMENT_IN;
    // set the service action
    cdb[CDB_1] = C_CAST(uint8_t, action);
    if (all)
    {
        cdb[CDB_1] |= BIT7;
    }
    // set lba field
    cdb[CDB_2] = M_Byte7(zoneID);
    cdb[CDB_3] = M_Byte6(zoneID);
    cdb[CDB_4] = M_Byte5(zoneID);
    cdb[CDB_5] = M_Byte4(zoneID);
    cdb[CDB_6] = M_Byte3(zoneID);
    cdb[CDB_7] = M_Byte2(zoneID);
    cdb[CDB_8] = M_Byte1(zoneID);
    cdb[CDB_9] = M_Byte0(zoneID);
    // number of zones
    cdb[CDB_10] = M_Byte1(numberOfZones);
    cdb[CDB_11] = M_Byte0(numberOfZones);
    // allocation length
    cdb[CDB_12] = M_Byte1(allocationLength);
    cdb[CDB_13] = M_Byte0(allocationLength);
    // action specific
    cdb[CDB_14]        = otherZoneDomainID;
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Zone Management In\n");
    if (allocationLength > 0)
    {
        explicit_zeroes(ptrData, allocationLength);
    }
    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength, dataDir,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Zone Management In", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Zone_Activate(const tDevice* M_NONNULL device,
                                                       bool                     all,
                                                       uint64_t                 zoneID,
                                                       uint16_t                 numberOfZones,
                                                       uint8_t                  otherZoneDomainID,
                                                       uint16_t                 allocationLength,
                                                       uint8_t* M_NONNULL       ptrData)
{
    return scsi_Zone_Management_In_ZD(device, ZM_ACTION_ZONE_ACTIVATE, all, zoneID, numberOfZones, otherZoneDomainID,
                                      allocationLength, ptrData);
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Zone_Query(const tDevice* M_NONNULL device,
                                                    bool                     all,
                                                    uint64_t                 zoneID,
                                                    uint16_t                 numberOfZones,
                                                    uint8_t                  otherZoneDomainID,
                                                    uint16_t                 allocationLength,
                                                    uint8_t* M_NONNULL       ptrData)
{
    return scsi_Zone_Management_In_ZD(device, ZM_ACTION_ZONE_QUERY, all, zoneID, numberOfZones, otherZoneDomainID,
                                      allocationLength, ptrData);
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Report_Zones(const tDevice* M_NONNULL device,
                                                      eZoneReportingOptions    reportingOptions,
                                                      bool                     partial,
                                                      uint32_t                 allocationLength,
                                                      uint64_t                 zoneStartLBA,
                                                      uint8_t* M_NONNULL       ptrData)
{
    return scsi_Zone_Management_In_Report(device, ZM_ACTION_REPORT_ZONES, 0, zoneStartLBA, partial,
                                          C_CAST(uint8_t, reportingOptions), allocationLength, ptrData);
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Report_Realms(const tDevice* M_NONNULL device,
                                                       eRealmsReportingOptions  reportingOptions,
                                                       uint32_t                 allocationLength,
                                                       uint64_t                 realmLocator,
                                                       uint8_t* M_NONNULL       ptrData)
{
    return scsi_Zone_Management_In_Report(device, ZM_ACTION_REPORT_REALMS, 0, realmLocator, false,
                                          C_CAST(uint8_t, reportingOptions), allocationLength, ptrData);
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Report_Zone_Domains(const tDevice* M_NONNULL    device,
                                                             eZoneDomainReportingOptions reportingOptions,
                                                             uint32_t                    allocationLength,
                                                             uint64_t                    zoneDomainLocator,
                                                             uint8_t* M_NONNULL          ptrData)
{
    return scsi_Zone_Management_In_Report(device, ZM_ACTION_REPORT_ZONE_DOMAINS, 0, zoneDomainLocator, false,
                                          C_CAST(uint8_t, reportingOptions), allocationLength, ptrData);
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Get_Physical_Element_Status(const tDevice* M_NONNULL device,
                                                                     uint32_t                 startingElement,
                                                                     uint32_t                 allocationLength,
                                                                     uint8_t                  filter,
                                                                     uint8_t                  reportType,
                                                                     uint8_t* M_NONNULL       ptrData)
{
    eReturnValues          ret     = FAILURE;
    eDataTransferDirection dataDir = XFER_DATA_IN;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);
    cdb[CDB_OPERATION_CODE] = 0x9E;
    // set the service action
    cdb[CDB_1] = 0x17;
    cdb[CDB_2] = RESERVED;
    cdb[CDB_3] = RESERVED;
    cdb[CDB_4] = RESERVED;
    cdb[CDB_5] = RESERVED;
    // starting element
    cdb[CDB_6] = M_Byte3(startingElement);
    cdb[CDB_7] = M_Byte2(startingElement);
    cdb[CDB_8] = M_Byte1(startingElement);
    cdb[CDB_9] = M_Byte0(startingElement);
    // allocation length
    cdb[CDB_10] = M_Byte3(allocationLength);
    cdb[CDB_11] = M_Byte2(allocationLength);
    cdb[CDB_12] = M_Byte1(allocationLength);
    cdb[CDB_13] = M_Byte0(allocationLength);
    // filter & report type bits
    cdb[CDB_14] =
        C_CAST(uint8_t, (filter << 6) |
                            (reportType & 0x0F)); // filter is 2 bits, report type is 4 bits. All others are reserved;
    cdb[CDB16_CONTROL] = set_Control_Field(false, false, false);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Get Physical Element Status\n");

    // send the command
    if (allocationLength == 0)
    {
        dataDir = XFER_NO_DATA;
    }
    else
    {
        explicit_zeroes(ptrData, allocationLength);
    }
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength, dataDir,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Get Physical Element Status", ret);
    return ret;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Remove_And_Truncate(const tDevice* M_NONNULL device,
                                                             uint64_t                 requestedCapacity,
                                                             uint32_t                 elementIdentifier)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    uint32_t timeout = UINT32_C(0);
    if (os_Is_Infinite_Timeout_Supported())
    {
        timeout = INFINITE_TIMEOUT_VALUE;
    }
    else
    {
        timeout = MAX_CMD_TIMEOUT_SECONDS;
    }

    set_Typical_SCSI_16B_CDB_Fields_64Bit_LBA(cdb, 0x9E, 0x18, requestedCapacity, elementIdentifier,
                                              set_Control_Field(false, false, false));

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Remove And Truncate\n");
    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN, timeout);
    print_tDevice_Return_Enum(device, "Remove And Truncate", ret);
    return ret;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Remove_Element_And_Modify_Zones(const tDevice* M_NONNULL device,
                                                                         uint32_t                 elementIdentifier)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    uint32_t timeout = UINT32_C(0);
    if (os_Is_Infinite_Timeout_Supported())
    {
        timeout = INFINITE_TIMEOUT_VALUE;
    }
    else
    {
        timeout = MAX_CMD_TIMEOUT_SECONDS;
    }

    set_Typical_SCSI_16B_CDB_Fields_64Bit_LBA(cdb, 0x9E, 0x1A, RESERVED, elementIdentifier,
                                              set_Control_Field(false, false, false));

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Remove Element And Modify Zones\n");
    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN, timeout);
    print_tDevice_Return_Enum(device, "Remove Element And Modify Zones", ret);
    return ret;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues scsi_Restore_Elements_And_Rebuild(const tDevice* M_NONNULL device)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_16);

    uint32_t timeout = UINT32_C(0);
    if (os_Is_Infinite_Timeout_Supported())
    {
        timeout = INFINITE_TIMEOUT_VALUE;
    }
    else
    {
        timeout = MAX_CMD_TIMEOUT_SECONDS;
    }

    set_Typical_SCSI_16B_CDB_Fields_64Bit_LBA(cdb, 0x9E, 0x19, RESERVED, RESERVED,
                                              set_Control_Field(false, false, false));

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Restore Elements and Rebuild\n");
    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN, timeout);
    print_tDevice_Return_Enum(device, "Restore Elements and Rebuild", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Persistent_Reserve_In(const tDevice* M_NONNULL device,
                                                               uint8_t                  serviceAction,
                                                               uint16_t                 allocationLength,
                                                               uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);
    cdb[CDB_OPERATION_CODE] = PERSISTENT_RESERVE_IN_CMD;
    // set the service action
    cdb[CDB_1] = get_bit_range_uint8(serviceAction, 4, 0);
    // reserved
    cdb[CDB_2] = RESERVED;
    cdb[CDB_3] = RESERVED;
    cdb[CDB_4] = RESERVED;
    cdb[CDB_5] = RESERVED;
    cdb[CDB_6] = RESERVED;
    // allocation length
    cdb[CDB_7]         = M_Byte1(allocationLength);
    cdb[CDB_8]         = M_Byte0(allocationLength);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                           "Sending SCSI Persistent Reserve In - %" PRIu8 "\n",
                                           C_CAST(uint8_t, get_bit_range_uint8(serviceAction, 4, 0)));
    // send the command
    if (ptrData && allocationLength)
    {
        explicit_zeroes(ptrData, allocationLength);
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, allocationLength,
                            XFER_DATA_IN, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Persistent Reserve In", ret);
    return ret;
}

OPENSEA_TRANSPORT_API eReturnValues scsi_Persistent_Reserve_Out(const tDevice* M_NONNULL device,
                                                                uint8_t                  serviceAction,
                                                                uint8_t                  scope,
                                                                uint8_t                  type,
                                                                uint32_t                 parameterListLength,
                                                                uint8_t* M_NULLABLE      ptrData)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_10);
    cdb[CDB_OPERATION_CODE] = PERSISTENT_RESERVE_OUT_CMD;
    // set the service action
    cdb[CDB_1] = get_bit_range_uint8(serviceAction, 4, 0);
    // scope & type
    cdb[CDB_2] = nibbles_To_Byte(M_Nibble0(scope), M_Nibble0(type));
    // reserved
    cdb[CDB_3] = RESERVED;
    cdb[CDB_4] = RESERVED;
    // allocation length
    cdb[CDB_5]         = M_Byte3(parameterListLength);
    cdb[CDB_6]         = M_Byte2(parameterListLength);
    cdb[CDB_7]         = M_Byte1(parameterListLength);
    cdb[CDB_8]         = M_Byte0(parameterListLength);
    cdb[CDB10_CONTROL] = set_Control_Field(false, false, false);

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                           "Sending SCSI Persistent Reserve Out - %" PRIu8 "\n",
                                           C_CAST(uint8_t, get_bit_range_uint8(serviceAction, 4, 0)));
    // send the command
    if (ptrData && parameterListLength)
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), ptrData, parameterListLength,
                            XFER_DATA_OUT, M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData),
                            SPC3_SENSE_LEN, DEFAULT_COMMAND_TIMEOUT);
    }
    else
    {
        ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                            M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                            DEFAULT_COMMAND_TIMEOUT);
    }
    print_tDevice_Return_Enum(device, "Persistent Reserve Out", ret);
    return ret;
}

M_PARAM_RO(1) OPENSEA_TRANSPORT_API eReturnValues scsi_Rezero_Unit(const tDevice* M_NONNULL device)
{
    eReturnValues ret = FAILURE;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);
    cdb[CDB_OPERATION_CODE] = REZERO_UNIT_CMD;
    cdb[CDB_1] = RESERVED; // technically has lun in here, but that is old SCSI2 ism that is long gone and is autofilled
                           // by low-level drivers on these old devices -TJE
    cdb[CDB_2]        = RESERVED;
    cdb[CDB_3]        = RESERVED;
    cdb[CDB_4]        = RESERVED;
    cdb[CDB6_CONTROL] = set_Control_Field(false, false, false);

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending SCSI Rezero Unit\n");
    // send the command
    ret = scsi_Send_Cdb(device, &cdb[CDB_OPERATION_CODE], SIZE_OF_STACK_ARRAY(cdb), M_NULLPTR, 0, XFER_NO_DATA,
                        M_CONST_CAST(uint8_t*, device->drive_info.lastCommandSenseData), SPC3_SENSE_LEN,
                        DEFAULT_COMMAND_TIMEOUT);
    print_tDevice_Return_Enum(device, "Rezero Unit", ret);
    return ret;
}
