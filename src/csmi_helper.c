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
#if defined(ENABLE_CSMI)

#    include "warning_ctl.h"
#    include <assert.h>
#    include <fcntl.h>
#    include <stddef.h> // offsetof
#    include <stdio.h>
#    include <stdlib.h>
#    include <string.h>
#    include <sys/types.h>
#    if defined(_WIN32)
#        include "intel_rst_helper.h"
#        include "predef_env_detect.h"
#        include "windows_version_detect.h" //for WinPE check
#        include "win_overlapped_io.h"      // bounded wait helper for overlapped I/O sites
#        include <tchar.h>
DISABLE_WARNING_4255
#        include <windows.h>
RESTORE_WARNING_4255
#    else
#        include <sys/ioctl.h>
#        include <unistd.h>
#    endif

#    include "bit_manip.h"
#    include "code_attributes.h"
#    include "error_translation.h"
#    include "io_utils.h"
#    include "math_utils.h"
#    include "memory_safety.h"
#    include "precision_timer.h"
#    include "string_utils.h"
#    include "type_conversion.h"

#    include "ata_helper_func.h"
#    include "cmds.h"
#    include "csmi_helper.h"
#    include "csmi_helper_func.h"
#    include "sat_helper_func.h"
#    include "sata_helper_func.h"
#    include "sata_types.h"
#    include "scsi_helper_func.h"

#    if defined(_DEBUG) && !defined(CSMI_DEBUG)
#        define CSMI_DEBUG
#    endif

extern bool validate_Device_Struct(versionBlock);

// functions to assist freeing csmi structures easily/safely
static M_INLINE void safe_free_csmi_raid_config(CSMI_SAS_RAID_CONFIG_BUFFER** raidconfig)
{
    safe_free_core(M_REINTERPRET_CAST(void**, raidconfig));
}

void print_Last_Error(lasterror_t lastError);

M_FUNC_ATTR_MALLOC static char* M_NULLABLE get_CSMI_IOCTL_Return_Code_String(uint32_t returnCode)
{
    char*   returnStr = M_NULLPTR;
    errno_t error     = 0;
    switch (returnCode)
    {
    case CSMI_SAS_STATUS_SUCCESS:
        error = safe_strdup(&returnStr, "CSMI SAS STATUS SUCCESS");
        break;
    case CSMI_SAS_STATUS_FAILED:
        error = safe_strdup(&returnStr, "CSMI SAS STATUS FAILED");
        break;
    case CSMI_SAS_STATUS_BAD_CNTL_CODE:
        error = safe_strdup(&returnStr, "CSMI SAS BAD CNTL CODE");
        break;
    case CSMI_SAS_STATUS_INVALID_PARAMETER:
        error = safe_strdup(&returnStr, "CSMI SAS INVALID PARAMETER");
        break;
    case CSMI_SAS_STATUS_WRITE_ATTEMPTED:
        error = safe_strdup(&returnStr, "CSMI SAS WRITE ATTEMPTED");
        break;
    case CSMI_SAS_RAID_SET_OUT_OF_RANGE:
        error = safe_strdup(&returnStr, "CSMI SAS RAID SET OUT OF RANGE");
        break;
    case CSMI_SAS_RAID_SET_BUFFER_TOO_SMALL:
        error = safe_strdup(&returnStr, "CSMI SAS RAID SET BUFFER TOO SMALL");
        break;
    case CSMI_SAS_RAID_SET_DATA_CHANGED:
        error = safe_strdup(&returnStr, "CSMI SAS RAID SET DATA CHANGED");
        break;
    case CSMI_SAS_PHY_INFO_NOT_CHANGEABLE:
        error = safe_strdup(&returnStr, "CSMI SAS PHY INFO NOT CHANGEABLE");
        break;
    case CSMI_SAS_LINK_RATE_OUT_OF_RANGE:
        error = safe_strdup(&returnStr, "CSMI SAS LINK RATE OUT OF RANGE");
        break;
    case CSMI_SAS_PHY_DOES_NOT_EXIST:
        error = safe_strdup(&returnStr, "CSMI SAS PHY DOES NOT EXIST");
        break;
    case CSMI_SAS_PHY_DOES_NOT_MATCH_PORT:
        error = safe_strdup(&returnStr, "CSMI SAS PHY DOES NOT MATCH PORT");
        break;
    case CSMI_SAS_PHY_CANNOT_BE_SELECTED:
        error = safe_strdup(&returnStr, "CSMI SAS PHY CANNOT BE SELECTED");
        break;
    case CSMI_SAS_SELECT_PHY_OR_PORT:
        error = safe_strdup(&returnStr, "CSMI SAS SELECT PHY OR PORT");
        break;
    case CSMI_SAS_PORT_DOES_NOT_EXIST:
        error = safe_strdup(&returnStr, "CSMI SAS PORT DOES NOT EXIST");
        break;
    case CSMI_SAS_PORT_CANNOT_BE_SELECTED:
        error = safe_strdup(&returnStr, "CSMI SAS PORT CANNOT BE SELECTED");
        break;
    case CSMI_SAS_CONNECTION_FAILED:
        error = safe_strdup(&returnStr, "CSMI SAS CONNECTION FAILED");
        break;
    case CSMI_SAS_NO_SATA_DEVICE:
        error = safe_strdup(&returnStr, "CSMI SAS NO SATA DEVICE");
        break;
    case CSMI_SAS_NO_SATA_SIGNATURE:
        error = safe_strdup(&returnStr, "CSMI SAS NO SATA SIGNATURE");
        break;
    case CSMI_SAS_SCSI_EMULATION:
        error = safe_strdup(&returnStr, "CSMI SAS SCSI EMULATION");
        break;
    case CSMI_SAS_NOT_AN_END_DEVICE:
        error = safe_strdup(&returnStr, "CSMI SAS NOT AN END DEVICE");
        break;
    case CSMI_SAS_NO_SCSI_ADDRESS:
        error = safe_strdup(&returnStr, "CSMI SAS NO SCSI ADDRESS");
        break;
    case CSMI_SAS_NO_DEVICE_ADDRESS:
        error = safe_strdup(&returnStr, "CSMI SAS NO DEVICE ADDRESS");
        break;
    default:
        if (asprintf(&returnStr, "Unknown CSMI IOCTL Return Code - 0x%" PRIX32, returnCode) < 0)
        {
            error = 1; // just needs to be non-zero
        }
        break;
    }
    if (error != 0)
    {
        safe_free(&returnStr);
        return M_NULLPTR;
    }
    return returnStr;
}

M_FUNC_ATTR_MALLOC static char* M_NULLABLE get_CSMI_Last_Error_String(lasterror_t lastError)
{
#    if defined(_WIN32)
    // Windows-specific implementation
    return get_windows_error_str(lastError);
#    else
    // Non-Windows implementation
    return get_strerror(lastError);
#    endif
}

M_DEPRECATED_REASON("Use get_CSMI_Last_Error_String to get the string and output it yourself instead.")
void print_Last_Error(lasterror_t lastError)
{
#    if defined(_WIN32)
    print_Windows_Error_To_Screen(lastError);
#    else
    print_Errno_To_Screen(lastError);
#    endif //_WIN32
}

static eReturnValues csmi_Return_To_OpenSea_Result(uint32_t returnCode)
{
    eReturnValues ret = SUCCESS;
    switch (returnCode)
    {
    case CSMI_SAS_STATUS_SUCCESS:
    case CSMI_SAS_RAID_SET_DATA_CHANGED: // not sure if this is just informative or an error
        ret = SUCCESS;
        break;
    case CSMI_SAS_STATUS_BAD_CNTL_CODE:
    case CSMI_SAS_STATUS_INVALID_PARAMETER:
    case CSMI_SAS_PHY_INFO_NOT_CHANGEABLE:
    case CSMI_SAS_PORT_CANNOT_BE_SELECTED:
    case CSMI_SAS_NO_SATA_SIGNATURE:
    case CSMI_SAS_SCSI_EMULATION:
    case CSMI_SAS_NO_SCSI_ADDRESS:
    case CSMI_SAS_NO_DEVICE_ADDRESS:
        ret = NOT_SUPPORTED;
        break;
    case CSMI_SAS_STATUS_WRITE_ATTEMPTED:
        ret = PERMISSION_DENIED;
        break;
    case CSMI_SAS_STATUS_FAILED:
    case CSMI_SAS_RAID_SET_OUT_OF_RANGE:
    case CSMI_SAS_RAID_SET_BUFFER_TOO_SMALL:
    case CSMI_SAS_LINK_RATE_OUT_OF_RANGE:
    case CSMI_SAS_PHY_DOES_NOT_EXIST:
    case CSMI_SAS_PHY_DOES_NOT_MATCH_PORT:
    case CSMI_SAS_PHY_CANNOT_BE_SELECTED:
    case CSMI_SAS_SELECT_PHY_OR_PORT:
    case CSMI_SAS_PORT_DOES_NOT_EXIST:
    case CSMI_SAS_CONNECTION_FAILED:
    case CSMI_SAS_NO_SATA_DEVICE:
    case CSMI_SAS_NOT_AN_END_DEVICE:
    default:
        ret = FAILURE;
        break;
    }
    return ret;
}

typedef struct s_csmiIOin
{
    CSMI_HANDLE deviceHandle;
    uint32_t    ioctlBufferSize;
    M_SIZED_BY(ioctlBufferSize) void* M_NONNULL ioctlBuffer;
    uint32_t ioctlCode; // CSMI IOCTL code. Linux needs this, Windows doesn't since it's in the header for Windows.
    char     ioctlSignature[8]; // Signature of the IOCTL to send
    uint32_t timeoutInSeconds;
    uint32_t dataLength; // The length of all the data AFTER the ioctl header. This helps track how much to
                         // send/receive. The structure trying to read or write sizeof(CSMI struct) or possibly larger
                         // for those that have variable length data
    uint32_t controllerNumber; // For Linux drivers, we need to specify the controller number since the drivers may
                               // manage more than a single controller at a time. This will be ignored in Linux
    const tDevice* M_NULLABLE
                     device; // Device pointer for device-aware printing. Can be NULL in device discovery functions.
    eVerbosityLevels csmiVerbosity;
    uint16_t         ioctlDirection; // Is this sending data (set) or receiving data (get). Needed for Linux
} csmiIOin, *ptrCsmiIOin;

typedef struct s_csmiIOout
{
    unsigned long bytesReturned; // Windows only and returned because it may be needed to fully process the result. Will
                                 // be 0 for other OSs
    int                    sysIoctlReturn; // to save return from calling DeviceIoControl or Ioctl functions.
    uint32_t* M_NULLABLE   lastError;      // pointer to store last error in. Optional
    seatimer_t* M_NULLABLE ioctlTimer;     // pointer to a timer to start and stop if the IOCTL needs timing.
} csmiIOout, *ptrCsmiIOout;

// static because this should be an internal function to be reused below for getting the other data
static eReturnValues issue_CSMI_IO(ptrCsmiIOin csmiIoInParams, ptrCsmiIOout csmiIoOutParams)
{
    eReturnValues ret              = SUCCESS;
    int           localIoctlReturn = 0; // This is OK in Windows because BOOL is a typedef for int
    seatimer_t*   timer            = M_NULLPTR;
    bool          localTimer       = false;
#    if defined(_WIN32)
    OVERLAPPED overlappedStruct;
    DWORD      lastError = DWORD_C(0);
#    else
    int lastError = 0;
#    endif
    PIOCTL_HEADER ioctlHeader =
        csmiIoInParams->ioctlBuffer; // ioctl buffer should point to the beginning where the header will be.
    if (csmiIoInParams == M_NULLPTR || csmiIoOutParams == M_NULLPTR || ioctlHeader == M_NULLPTR)
    {
        return BAD_PARAMETER;
    }
    timer = csmiIoOutParams->ioctlTimer;
    if (timer == M_NULLPTR)
    {
        timer      = M_REINTERPRET_CAST(seatimer_t*, safe_calloc(1, sizeof(seatimer_t)));
        localTimer = true;
    }

    // setup the IOCTL header for each OS
    // memset to zero first
    M_INITIALIZE_STRUCTURE(ioctlHeader, sizeof(IOCTL_HEADER));
    // fill in common things
    ioctlHeader->Timeout    = csmiIoInParams->timeoutInSeconds;
    ioctlHeader->ReturnCode = CSMI_SAS_STATUS_SUCCESS;
    ioctlHeader->Length     = csmiIoInParams->dataLength;

    print_tDevice_Verbose_String(csmiIoInParams->device, VERBOSITY_COMMAND_NAMES, "\n---Sending CSMI IO---\n");
#    if defined(_WIN32)
    // finish OS specific IOHEADER setup
    ioctlHeader->ControlCode  = csmiIoInParams->ioctlCode;
    ioctlHeader->HeaderLength = sizeof(SRB_IO_CONTROL);
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioctlHeader->Signature, 8, csmiIoInParams->ioctlSignature, 8),
                             "Signatures should always be 8 bytes for Windows IOCTLs. This should always pass!");
    // overlapped support
    M_INITIALIZE_STRUCTURE(&overlappedStruct, sizeof(OVERLAPPED));
    overlappedStruct.hEvent = CreateEvent(M_NULLPTR, TRUE, FALSE, M_NULLPTR);
    if (!overlappedStruct.hEvent)
    {
        if (localTimer)
        {
            safe_free_seatimer(&timer);
        }
        return MEMORY_FAILURE;
    }
    // issue the IO
    start_Timer(timer);
    localIoctlReturn =
        DeviceIoControl(csmiIoInParams->deviceHandle, IOCTL_SCSI_MINIPORT, csmiIoInParams->ioctlBuffer,
                        csmiIoInParams->ioctlBufferSize, csmiIoInParams->ioctlBuffer, csmiIoInParams->ioctlBufferSize,
                        &csmiIoOutParams->bytesReturned, &overlappedStruct);
    if (ERROR_IO_PENDING ==
        GetLastError()) // This will only happen for overlapped commands. If the drive is opened without the overlapped
                        // flag, everything will work like old synchronous code.-TJE
    {
        eReturnValues waitRet = win_Wait_For_Overlapped_IO_Completion(
            csmiIoInParams->deviceHandle, &overlappedStruct, &csmiIoOutParams->bytesReturned,
            csmiIoInParams->device, csmiIoInParams->timeoutInSeconds);
        localIoctlReturn = (SUCCESS == waitRet) ? 1 : 0;
        lastError        = GetLastError();
        if (csmiIoOutParams->lastError)
        {
            *csmiIoOutParams->lastError = lastError;
        }
        if (TIMEOUT == waitRet)
        {
            // I/O is still pending past the programed timeout + grace, so intentionally do not touch the ioctl
            // buffer or close the completion event; the kernel may still reference them. -TJE
            csmiIoOutParams->sysIoctlReturn = localIoctlReturn;
            if (localTimer)
            {
                safe_free_seatimer(&timer);
            }
            return TIMEOUT;
        }
    }
    else if (GetLastError() != ERROR_SUCCESS)
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }
    stop_Timer(timer);
    CloseHandle(overlappedStruct.hEvent); // close the overlapped handle since it isn't needed any more...-TJE
    overlappedStruct.hEvent = M_NULLPTR;
    lastError               = GetLastError();
    if (csmiIoOutParams->lastError)
    {
        *csmiIoOutParams->lastError = lastError;
    }
    // print_Windows_Error_To_Screen(GetLastError());
#    else  // Linux or other 'nix systems
    // finish OS specific IOHEADER setup
    ioctlHeader->IOControllerNumber = csmiIoInParams->controllerNumber;
    ioctlHeader->Direction          = csmiIoInParams->ioctlDirection;
    // issue the IO
    start_Timer(timer);
    DISABLE_WARNING_SIGN_CONVERSION;
    localIoctlReturn = ioctl(csmiIoInParams->deviceHandle, csmiIoInParams->ioctlCode, csmiIoInParams->ioctlBuffer);
    RESTORE_WARNING_SIGN_CONVERSION;
    stop_Timer(timer);
    lastError = errno;
    if (csmiIoOutParams->lastError)
    {
        *csmiIoOutParams->lastError = C_CAST(unsigned int, lastError);
    }
#    endif //_WIN32
    print_tDevice_Verbose_String(csmiIoInParams->device, VERBOSITY_COMMAND_NAMES, "\tCSMI IO results:\n");
    print_tDevice_Verbose_Formatted_String(csmiIoInParams->device, VERBOSITY_COMMAND_NAMES, "\t\tIO returned: %d\n",
                                           localIoctlReturn);
    print_tDevice_Verbose_String(csmiIoInParams->device, VERBOSITY_COMMAND_NAMES, "\t\tLast error meaning: ");
    char* lastErrorStr = get_CSMI_Last_Error_String(lastError);
    if (lastErrorStr)
    {
        print_tDevice_Verbose_Formatted_String(csmiIoInParams->device, VERBOSITY_COMMAND_NAMES, "%s", lastErrorStr);
        safe_free(&lastErrorStr);
    }
    print_tDevice_Verbose_String(csmiIoInParams->device, VERBOSITY_COMMAND_NAMES, "\t\tCSMI Error Code: ");
    char* returnCodeStr = get_CSMI_IOCTL_Return_Code_String(ioctlHeader->ReturnCode);
    if (returnCodeStr)
    {
        print_tDevice_Verbose_Formatted_String(csmiIoInParams->device, VERBOSITY_COMMAND_NAMES, "%s\n", returnCodeStr);
        safe_free(&returnCodeStr);
    }
    print_tDevice_Verbose_String(csmiIoInParams->device, VERBOSITY_COMMAND_NAMES, "\t\tCompletion time: ");
    if (timer)
    {
        print_Command_Time_Verbose(csmiIoInParams->device, VERBOSITY_COMMAND_NAMES, get_Nano_Seconds(*timer));
    }
    else
    {
        print_tDevice_Verbose_String(csmiIoInParams->device, VERBOSITY_COMMAND_NAMES, "Error getting command time\n");
    }
    print_tDevice_Verbose_String(csmiIoInParams->device, VERBOSITY_COMMAND_NAMES, "\n");
    csmiIoOutParams->sysIoctlReturn = localIoctlReturn;
    if (localTimer)
    {
        safe_free_seatimer(&timer);
    }
    return ret;
}

/*
Examples from different drivers/configurations:
====CSMI Driver Info====
    Driver Name: rcraid
    Description: AMD-RAID Controller [storport] Device Driver
    Driver Version: 9.3.0.38
    CSMI Version: 1.7

====CSMI Driver Info====
    Driver Name: iaStorE
    Description: Intel Virtual RAID on CPU
    Driver Version: 7.7.0.1260
    CSMI Version: 0.76

====CSMI Driver Info====
    Driver Name: iaStorAC
    Description: Intel(R) Rapid Storage Technology
    Driver Version: 17.8.0.1065
    CSMI Version: 0.81

====CSMI Driver Info====
    Driver Name: iaStorAC
    Description: Intel(R) Rapid Storage Technology
    Driver Version: 17.9.2.1013
    CSMI Version: 0.81

====CSMI Driver Info====
    Driver Name: HpCISSS3.sys
    Description: Smart Array SAS/SATA Controller Storport Driver
    Driver Version: 63.12.0.64
    CSMI Version: 0.82

====CSMI Driver Info====
    Driver Name: arcsas
    Description: Adaptec RAID Storport Driver
    Driver Version: 7.5.59005.0
    CSMI Version: 0.82

====CSMI Driver Info====
    Driver Name: iaStorVD
    Description: Intel(R) Rapid Storage Technology
    Driver Version: 19.2.0.1003
    CSMI Version: 0.81

*/
static eKnownCSMIDriver get_Known_CSMI_Driver_Type(PCSMI_SAS_DRIVER_INFO driverInfo)
{
    eKnownCSMIDriver csmiDriverType = CSMI_DRIVER_UNKNOWN;
    if (driverInfo)
    {
        // TODO: May need to track specific driver versions if capabilities vary significantly at any point-TJE
        if (strstr(C_CAST(const char*, driverInfo->szName), "iaStorAC"))
        {
            // classic intel rapid storage technology
            csmiDriverType = CSMI_DRIVER_INTEL_RAPID_STORAGE_TECHNOLOGY;
        }
        else if (strstr(C_CAST(const char*, driverInfo->szName), "iaStorE"))
        {
            // intel virtual raid on chip (VROC)
            csmiDriverType = CSMI_DRIVER_INTEL_VROC;
        }
        else if (strstr(C_CAST(const char*, driverInfo->szName), "iaStorVD"))
        {
            // intel rapid storage technology VD driver. No idea what VD means or how it differs yet.
            csmiDriverType = CSMI_DRIVER_INTEL_RAPID_STORAGE_TECHNOLOGY_VD;
        }
        // Check for a generic Intel match LAST. Check all other intel driver variants above this condition to have a
        // better intel driver classification!
        else if (strstr(C_CAST(const char*, driverInfo->szName), "iaStor"))
        {
            // some kind of intel driver. Not sure all of the capabilities, but we are unable to further discover
            // anything else about it for now.
            csmiDriverType = CSMI_DRIVER_INTEL_GENERIC;
        }
        else if (strstr(C_CAST(const char*, driverInfo->szName), "rcraid"))
        {
            // amd's CSMI compatible RAID driver for SATA raid chipsets
            csmiDriverType = CSMI_DRIVER_AMD_RCRAID;
        }
        else if (strstr(C_CAST(const char*, driverInfo->szName), "HpCISSS3") ||
                 strstr(C_CAST(const char*, driverInfo->szName),
                        "HpCISSs3")) // need to check if final s can also be lowercase
        {
            csmiDriverType = CSMI_DRIVER_HPCISS;
        }
        else if (strstr(C_CAST(const char*, driverInfo->szName), "arcsas"))
        {
            csmiDriverType = CSMI_DRIVER_ARCSAS;
        }
        else if (strstr(C_CAST(const char*, driverInfo->szName), "HpSAMD"))
        {
            csmiDriverType = CSMI_DRIVER_HPSAMD;
        }
        // As more driver names found, check them here.
    }
#    if defined(_DEBUG)
    printf("Known driver = %d\n", csmiDriverType);
#    endif //_DEBUG
    return csmiDriverType;
}

static bool is_Intel_Driver(eKnownCSMIDriver knownDriver)
{
    bool isIntel = false;
    switch (knownDriver)
    {
    case CSMI_DRIVER_INTEL_RAPID_STORAGE_TECHNOLOGY:
    case CSMI_DRIVER_INTEL_VROC:
    case CSMI_DRIVER_INTEL_RAPID_STORAGE_TECHNOLOGY_VD:
    case CSMI_DRIVER_INTEL_GENERIC:
        isIntel = true;
        break;
    default:
        break;
    }
    return isIntel;
}

// More for debugging than anything else
static void print_CSMI_Driver_Info(const tDevice* M_NULLABLE device, PCSMI_SAS_DRIVER_INFO driverInfo)
{
    if (driverInfo)
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n====CSMI Driver Info====\n");
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tDriver Name: %s\n",
                                               driverInfo->szName);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tDescription: %s\n",
                                               driverInfo->szDescription);
        print_tDevice_Verbose_Formatted_String(
            device, VERBOSITY_COMMAND_VERBOSE,
            "\tDriver Version: %" CPRIu16 ".%" CPRIu16 ".%" CPRIu16 ".%" CPRIu16 "\n", driverInfo->usMajorRevision,
            driverInfo->usMinorRevision, driverInfo->usBuildRevision, driverInfo->usReleaseRevision);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "\tCSMI Version: %" CPRIu16 ".%" CPRIu16 "\n",
                                               driverInfo->usCSMIMajorRevision, driverInfo->usCSMIMinorRevision);
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n");
    }
}

M_PARAM_RW(3)
OPENSEA_TRANSPORT_API eReturnValues csmi_Get_Driver_Info(CSMI_HANDLE                  deviceHandle,
                                                         uint32_t                     controllerNumber,
                                                         PCSMI_SAS_DRIVER_INFO_BUFFER driverInfoBuffer,
                                                         const tDevice* M_NULLABLE    device)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    M_INITIALIZE_STRUCTURE(driverInfoBuffer, sizeof(CSMI_SAS_DRIVER_INFO_BUFFER));

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = driverInfoBuffer;
    ioIn.ioctlBufferSize  = sizeof(CSMI_SAS_DRIVER_INFO_BUFFER);
    ioIn.dataLength       = sizeof(CSMI_SAS_DRIVER_INFO_BUFFER) - sizeof(IOCTL_HEADER);
    ioIn.ioctlCode        = CC_CSMI_SAS_GET_DRIVER_INFO;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_READ;
    ioIn.timeoutInSeconds = CSMI_ALL_TIMEOUT;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_ALL_SIGNATURE, safe_strlen(CSMI_ALL_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Get Driver Info\n");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        // The command is still pending and the kernel may still reference its buffer, so do not parse it. -TJE
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(driverInfoBuffer->IoctlHeader.ReturnCode);
        print_CSMI_Driver_Info(device, &driverInfoBuffer->Information);
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Get Driver Info\n", ret);

    return ret;
}

static void print_CSMI_Controller_Configuration(const tDevice* M_NULLABLE device, PCSMI_SAS_CNTLR_CONFIG config)
{
    if (config)
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n====CSMI Controller Configuration====\n");
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "\tBase IO Address: %08" CPRIX32 "h\n", config->uBaseIoAddress);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "\tBase Memory Address: %08" CPRIX32 "%08" CPRIX32 "h\n",
                                               config->BaseMemoryAddress.uHighPart, config->BaseMemoryAddress.uLowPart);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tBoard ID: %08" CPRIX32 "h\n",
                                               config->uBoardID);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tVendor ID: %04" CPRIX16 "h\n",
                                               M_Word0(M_STATIC_CAST(uint32_t, config->uBoardID)));
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSubsystem ID: %04" CPRIX16 "h\n",
                                               M_Word1(M_STATIC_CAST(uint32_t, config->uBoardID)));
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tSlot Number: ");
        if (SLOT_NUMBER_UNKNOWN == config->usSlotNumber)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Unknown\n");
        }
        else
        {
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "%" CPRIu16 "\n",
                                                   config->usSlotNumber);
        }
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tController Class: ");
        if (CSMI_SAS_CNTLR_CLASS_HBA == config->bControllerClass)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "HBA\n");
        }
        else
        {
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Unknown - %" CPRIu8 "\n",
                                                   config->bControllerClass);
        }
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tIO Bus Type: ");
        switch (config->bIoBusType)
        {
        case CSMI_SAS_BUS_TYPE_PCI:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "PCI\n");
            break;
        case CSMI_SAS_BUS_TYPE_PCMCIA:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "PCMCIA\n");
            break;
        default:
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Unknown - %" CPRIu8 "\n",
                                                   config->bIoBusType);
            break;
        }
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tBus Address\n");
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tBus Number: %" CPRIu8 "\n",
                                               config->BusAddress.PciAddress.bBusNumber);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tDevice Number: %" CPRIu8 "\n",
                                               config->BusAddress.PciAddress.bDeviceNumber);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tFunction Number: %" CPRIu8 "\n",
                                               config->BusAddress.PciAddress.bFunctionNumber);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tSerial Number: %s\n",
                                               config->szSerialNumber);
        print_tDevice_Verbose_Formatted_String(
            device, VERBOSITY_COMMAND_VERBOSE,
            "\tController Version: %" CPRIu16 ".%" CPRIu16 ".%" CPRIu16 ".%" CPRIu16 "\n", config->usMajorRevision,
            config->usMinorRevision, config->usBuildRevision, config->usReleaseRevision);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "\tBIOS Version: %" CPRIu16 ".%" CPRIu16 ".%" CPRIu16 ".%" CPRIu16 "\n",
                                               config->usBIOSMajorRevision, config->usBIOSMinorRevision,
                                               config->usBIOSBuildRevision, config->usBIOSReleaseRevision);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "\tController Flags (%08" CPRIX32 "h):\n", config->uControllerFlags);
        if (config->uControllerFlags & CSMI_SAS_CNTLR_SAS_HBA)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSAS HBA\n");
        }
        if (config->uControllerFlags & CSMI_SAS_CNTLR_SAS_RAID)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSAS RAID\n");
        }
        if (config->uControllerFlags & CSMI_SAS_CNTLR_SATA_HBA)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSATA HBA\n");
        }
        if (config->uControllerFlags & CSMI_SAS_CNTLR_SATA_RAID)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSATA RAID\n");
        }
        if (config->uControllerFlags & CSMI_SAS_CNTLR_SMART_ARRAY)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSmart Array\n");
        }
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "\tRedundant Controller Version: %" CPRIu16 ".%" CPRIu16 ".%" CPRIu16
                                               ".%" CPRIu16 "\n",
                                               config->usRromMajorRevision, config->usRromMinorRevision,
                                               config->usRromBuildRevision, config->usRromReleaseRevision);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "\tRedundant BIOS Version: %" CPRIu16 ".%" CPRIu16 ".%" CPRIu16
                                               ".%" CPRIu16 "\n",
                                               config->usRromBIOSMajorRevision, config->usRromBIOSMinorRevision,
                                               config->usRromBIOSBuildRevision, config->usRromBIOSReleaseRevision);
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n");
    }
}

OPENSEA_TRANSPORT_API eReturnValues
csmi_Get_Controller_Configuration(CSMI_HANDLE                             deviceHandle,
                                  uint32_t                                controllerNumber,
                                  PCSMI_SAS_CNTLR_CONFIG_BUFFER M_NONNULL ctrlConfigBuffer,
                                  const tDevice* M_NULLABLE               device)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    M_INITIALIZE_STRUCTURE(ctrlConfigBuffer, sizeof(CSMI_SAS_CNTLR_CONFIG_BUFFER));

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = ctrlConfigBuffer;
    ioIn.ioctlBufferSize  = sizeof(CSMI_SAS_CNTLR_CONFIG_BUFFER);
    ioIn.dataLength       = sizeof(CSMI_SAS_CNTLR_CONFIG_BUFFER) - sizeof(IOCTL_HEADER);
    ioIn.ioctlCode        = CC_CSMI_SAS_GET_CNTLR_CONFIG;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_READ;
    ioIn.timeoutInSeconds = CSMI_ALL_TIMEOUT;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_ALL_SIGNATURE, safe_strlen(CSMI_ALL_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Get Controller Configuration\n");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(ctrlConfigBuffer->IoctlHeader.ReturnCode);
        print_CSMI_Controller_Configuration(device, &ctrlConfigBuffer->Configuration);
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Get Controller Configuration\n", ret);

    return ret;
}

static void print_CSMI_Controller_Status(const tDevice* M_NULLABLE device, PCSMI_SAS_CNTLR_STATUS status)
{
    if (status)
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n====CSMI Controller Status====\n");
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tStatus: ");
        switch (status->uStatus)
        {
        case CSMI_SAS_CNTLR_STATUS_GOOD:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Good\n");
            break;
        case CSMI_SAS_CNTLR_STATUS_FAILED:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Failed\n");
            break;
        case CSMI_SAS_CNTLR_STATUS_OFFLINE:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Offline\n");
            break;
        case CSMI_SAS_CNTLR_STATUS_POWEROFF:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Powered Off\n");
            break;
        default:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Unknown\n");
            break;
        }
        if (status->uStatus == CSMI_SAS_CNTLR_STATUS_OFFLINE)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tOffline Reason: ");
            switch (status->uOfflineReason)
            {
            case CSMI_SAS_OFFLINE_REASON_NO_REASON:
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "No Reason\n");
                break;
            case CSMI_SAS_OFFLINE_REASON_INITIALIZING:
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Initializing\n");
                break;
            case CSMI_SAS_OFFLINE_REASON_BACKSIDE_BUS_DEGRADED:
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Backside Bus Degraded\n");
                break;
            case CSMI_SAS_OFFLINE_REASON_BACKSIDE_BUS_FAILURE:
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Backside Bus Failure\n");
                break;
            default:
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Unknown\n");
                break;
            }
        }
    }
}

OPENSEA_TRANSPORT_API eReturnValues csmi_Get_Controller_Status(CSMI_HANDLE                             deviceHandle,
                                                               uint32_t                                controllerNumber,
                                                               PCSMI_SAS_CNTLR_STATUS_BUFFER M_NONNULL ctrlStatusBuffer,
                                                               const tDevice* M_NULLABLE               device)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    M_INITIALIZE_STRUCTURE(ctrlStatusBuffer, sizeof(CSMI_SAS_CNTLR_STATUS_BUFFER));

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = ctrlStatusBuffer;
    ioIn.ioctlBufferSize  = sizeof(CSMI_SAS_CNTLR_STATUS_BUFFER);
    ioIn.dataLength       = sizeof(CSMI_SAS_CNTLR_STATUS_BUFFER) - sizeof(IOCTL_HEADER);
    ioIn.ioctlCode        = CC_CSMI_SAS_GET_CNTLR_STATUS;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_READ;
    ioIn.timeoutInSeconds = CSMI_ALL_TIMEOUT;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_ALL_SIGNATURE, safe_strlen(CSMI_ALL_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Get Controller Status\n");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(ctrlStatusBuffer->IoctlHeader.ReturnCode);
        print_CSMI_Controller_Status(device, &ctrlStatusBuffer->Status);
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Get Controller Status\n", ret);

    return ret;
}

// NOTE: This function needs the firmwareBuffer to be allocated with additional length for the firmware to send to the
// controller. In order to make this simple, we will assume the caller has already copied the controller firmware to the
// buffer, but we still need the total length
OPENSEA_TRANSPORT_API eReturnValues
csmi_Controller_Firmware_Download(CSMI_HANDLE                                  deviceHandle,
                                  uint32_t                                     controllerNumber,
                                  PCSMI_SAS_FIRMWARE_DOWNLOAD_BUFFER M_NONNULL firmwareBuffer,
                                  uint32_t                                     firmwareBufferTotalLength,
                                  uint32_t                                     downloadFlags,
                                  const tDevice* M_NULLABLE                    device,
                                  uint32_t                                     timeoutSeconds)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    if (0 != safe_memset(firmwareBuffer, firmwareBufferTotalLength, 0,
                         sizeof(CSMI_SAS_FIRMWARE_DOWNLOAD_BUFFER) -
                             1)) // Memsetting ONLY the header and flags section so that the firmware we are sending is
                                 // left untouched.
    {
        return MEMORY_FAILURE;
    }

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = firmwareBuffer;
    ioIn.ioctlBufferSize  = firmwareBufferTotalLength;
    ioIn.dataLength       = C_CAST(uint32_t, firmwareBufferTotalLength - sizeof(IOCTL_HEADER));
    ioIn.ioctlCode        = CC_CSMI_SAS_FIRMWARE_DOWNLOAD;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_WRITE;
    ioIn.timeoutInSeconds = timeoutSeconds;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_ALL_SIGNATURE, safe_strlen(CSMI_ALL_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    firmwareBuffer->Information.uDownloadFlags = downloadFlags;
    firmwareBuffer->Information.uBufferLength =
        C_CAST(uint32_t, firmwareBufferTotalLength - sizeof(CSMI_SAS_FIRMWARE_DOWNLOAD_BUFFER)); //-1???

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Controller Firmware Download\n");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(firmwareBuffer->IoctlHeader.ReturnCode);
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Controller Firmware Download\n", ret);

    return ret;
}

static void print_CSMI_RAID_Info(const tDevice* M_NULLABLE device, PCSMI_SAS_RAID_INFO raidInfo)
{
    if (raidInfo)
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n====CSMI RAID Info====\n");
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "\tNumber of RAID Sets: %" CPRIu32 "\n", raidInfo->uNumRaidSets);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "\tMaximum # of drives per set: %" CPRIu32 "\n",
                                               raidInfo->uMaxDrivesPerSet);
        // Check if remaining bytes are zeros. This helps track differences between original CSMI spec and some drivers
        // that added onto it.
        if (!is_Empty(M_REINTERPRET_CAST(void*, raidInfo),
                      92)) // 92 is original reserved length from original documentation...can
                           // change to something else based on actual structure size if needed
        {
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                   "\tMaximum # of RAID Sets: %" CPRIu32 "\n", raidInfo->uMaxRaidSets);
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                   "\tMaximum # of RAID Types: %" CPRIu8 "\n", raidInfo->bMaxRaidTypes);
            print_tDevice_Verbose_Formatted_String(
                device, VERBOSITY_COMMAND_VERBOSE, "\tMinimum RAID Set Blocks: %" PRIu64 "\n",
                M_DWordsTo8ByteValue(raidInfo->ulMinRaidSetBlocks.uHighPart, raidInfo->ulMinRaidSetBlocks.uLowPart));
            print_tDevice_Verbose_Formatted_String(
                device, VERBOSITY_COMMAND_VERBOSE, "\tMaximum RAID Set Blocks: %" PRIu64 "\n",
                M_DWordsTo8ByteValue(raidInfo->ulMaxRaidSetBlocks.uHighPart, raidInfo->ulMaxRaidSetBlocks.uLowPart));
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                   "\tMaximum Physical Drives: %" CPRIu32 "\n",
                                                   raidInfo->uMaxPhysicalDrives);
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                   "\tMaximum Extents: %" CPRIu32 "\n", raidInfo->uMaxExtents);
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                   "\tMaximum Modules: %" CPRIu32 "\n", raidInfo->uMaxModules);
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                   "\tMaximum Transformational Memory: %" CPRIu32 "\n",
                                                   raidInfo->uMaxTransformationMemory);
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tChange Count: %" CPRIu32 "\n",
                                                   raidInfo->uChangeCount);
            // Add another is_Empty here for 44 bytes if other things get added here.
        }
    }
}

// Sample RAID info outputs from some drivers:
// AMD rcraid: - 1 non-RAID drive and 1 RAID with 2 drives.
//====CSMI RAID Info====
//	Number of RAID Sets: 3
//	Maximum # of drives per set: 16
//	Maximum # of RAID Sets: 16
//	Maximum # of RAID Types: 14
//	Minimum RAID Set Blocks: 2048
//	Maximum RAID Set Blocks: 18446744073709551615
//	Maximum Physical Drives: 16
//	Maximum Extents: 1
//	Maximum Modules: 0
//	Maximum Transformational Memory: 0
//	Change Count: 0

// Intel iaStorE: - 1 raid with 2 drives
//====CSMI RAID Info====
//	Number of RAID Sets: 1
//	Maximum # of drives per set: 2

// ArcSAS - all "raids" are individual drives. RAID config does NOT work
//====CSMI RAID Info====
//	Number of RAID Sets: 23
//	Maximum # of drives per set: 128

M_PARAM_RW(3)
OPENSEA_TRANSPORT_API eReturnValues csmi_Get_RAID_Info(CSMI_HANDLE                deviceHandle,
                                                       uint32_t                   controllerNumber,
                                                       PCSMI_SAS_RAID_INFO_BUFFER raidInfoBuffer,
                                                       const tDevice* M_NULLABLE  device)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    M_INITIALIZE_STRUCTURE(raidInfoBuffer, sizeof(CSMI_SAS_RAID_INFO_BUFFER));

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = raidInfoBuffer;
    ioIn.ioctlBufferSize  = sizeof(CSMI_SAS_RAID_INFO_BUFFER);
    ioIn.dataLength       = sizeof(CSMI_SAS_RAID_INFO_BUFFER) - sizeof(IOCTL_HEADER);
    ioIn.ioctlCode        = CC_CSMI_SAS_GET_RAID_INFO;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_READ;
    ioIn.timeoutInSeconds = CSMI_RAID_TIMEOUT;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_RAID_SIGNATURE, safe_strlen(CSMI_RAID_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Get RAID Info\n");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(raidInfoBuffer->IoctlHeader.ReturnCode);
        print_CSMI_RAID_Info(device, &raidInfoBuffer->Information);
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Get RAID Info\n", ret);

    return ret;
}

static void print_CSMI_RaidType(__u8 bRaidType)
{
    switch (bRaidType)
    {
    case CSMI_SAS_RAID_TYPE_NONE:
        print_str("None\n");
        break;
    case CSMI_SAS_RAID_TYPE_0:
        print_str("0\n");
        break;
    case CSMI_SAS_RAID_TYPE_1:
        print_str("1\n");
        break;
    case CSMI_SAS_RAID_TYPE_10:
        print_str("10\n");
        break;
    case CSMI_SAS_RAID_TYPE_5:
        print_str("5\n");
        break;
    case CSMI_SAS_RAID_TYPE_15:
        print_str("15\n");
        break;
    case CSMI_SAS_RAID_TYPE_6:
        print_str("6\n");
        break;
    case CSMI_SAS_RAID_TYPE_50:
        print_str("50\n");
        break;
    case CSMI_SAS_RAID_TYPE_VOLUME:
        print_str("Volume\n");
        break;
    case CSMI_SAS_RAID_TYPE_1E:
        print_str("1E\n");
        break;
    case CSMI_SAS_RAID_TYPE_OTHER:
        print_str("Other\n");
        break;
    default:
        print_str("Unknown\n");
        break;
    }
}

static void print_CSMI_RAID_Failure_Code(__u32 uFailureCode)
{
    switch (uFailureCode)
    {
    case CSMI_SAS_FAIL_CODE_OK:
        print_str("No Error\n");
        break;
    case CSMI_SAS_FAIL_CODE_PARAMETER_INVALID:
        print_str("Parameter Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_TRANSFORM_PRIORITY_INVALID:
        print_str("Transform Priority Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_REBUILD_PRIORITY_INVALID:
        print_str("Rebuild Priority Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_CACHE_RATIO_INVALID:
        print_str("Cache Ratio Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_SURFACE_SCAN_INVALID:
        print_str("Surface Scan Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_CLEAR_CONFIGURATION_INVALID:
        print_str("Clear Configuration Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_ELEMENT_INDEX_INVALID:
        print_str("Element Index Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_SUBELEMENT_INDEX_INVALID:
        print_str("Subelement Index Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_EXTENT_INVALID:
        print_str("Extent Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_BLOCK_COUNT_INVALID:
        print_str("Block Count Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_DRIVE_INDEX_INVALID:
        print_str("Drive Index Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_EXISTING_LUN_INVALID:
        print_str("Existing LUN Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_RAID_TYPE_INVALID:
        print_str("RAID Type Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_STRIPE_SIZE_INVALID:
        print_str("Stripe Size Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_TRANSFORMATION_INVALID:
        print_str("Transformation Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_CHANGE_COUNT_INVALID:
        print_str("Change Count Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_ENUMERATION_TYPE_INVALID:
        print_str("Enumeration Type Invalid\n");
        break;
    case CSMI_SAS_FAIL_CODE_EXCEEDED_RAID_SET_COUNT:
        print_str("Exceeded RAID Set Count\n");
        break;
    case CSMI_SAS_FAIL_CODE_DUPLICATE_LUN:
        print_str("Duplicate LUN\n");
        break;
    case CSMI_SAS_FAIL_CODE_WAIT_FOR_OPERATION:
        print_str("Wait For Operation\n");
        break;
    default:
        printf("Unknown Failure Code: %" CPRIu32 "\n", uFailureCode);
        break;
    }
}

// More explicit check that is_Empty call and avoids false positive stringop overflow warning
static M_INLINE bool is_Config_Last_20B_Empty(PCSMI_SAS_RAID_CONFIG config)
{
    bool empty = true;
    if (config)
    {
        if (config->bDataType != 0)
        {
            empty = false;
        }
        else
        {
            for (size_t iter = 0; iter < sizeof(config->bReserved); ++iter)
            {
                if (config->bReserved[iter] != 0)
                {
                    empty = false;
                    break;
                }
            }
            if (empty)
            {
                if (config->uFailureCode != 0 || config->uChangeCount != 0)
                {
                    empty = false;
                }
            }
        }
    }
    return empty;
}

// TODO: Need to pass in CSMI version information
static void print_CSMI_RAID_Config(const tDevice* M_NULLABLE device,
                                   PCSMI_SAS_RAID_CONFIG     config,
                                   uint32_t                  configLength)
{
    if (config)
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n====CSMI RAID Configuration====\n");
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tRAID Set Index: %" CPRIu32 "\n",
                                               config->uRaidSetIndex);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tCapacity (MB): %" CPRIu32 "\n",
                                               config->uCapacity);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tStripe Size (KB): %" CPRIu32 "\n",
                                               config->uStripeSize);
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tRAID Type: ");
        print_CSMI_RaidType(config->bRaidType);
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tStatus: ");
        switch (config->bStatus)
        {
        case CSMI_SAS_RAID_SET_STATUS_OK:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "OK\n");
            break;
        case CSMI_SAS_RAID_SET_STATUS_DEGRADED:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Degraded\n");
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                   "\tFailed Drive Index: %" CPRIu8 "\n", config->bInformation);
            break;
        case CSMI_SAS_RAID_SET_STATUS_REBUILDING:
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Rebuilding - %" CPRIu8 "%%\n",
                                                   config->bInformation);
            break;
        case CSMI_SAS_RAID_SET_STATUS_FAILED:
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Failed - %" CPRIu8 "\n",
                                                   config->bInformation);
            break;
        case CSMI_SAS_RAID_SET_STATUS_OFFLINE:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Offline\n");
            break;
        case CSMI_SAS_RAID_SET_STATUS_TRANSFORMING:
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Transforming - %" CPRIu8 "%%\n",
                                                   config->bInformation);
            break;
        case CSMI_SAS_RAID_SET_STATUS_QUEUED_FOR_REBUILD:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Queued for Rebuild\n");
            break;
        case CSMI_SAS_RAID_SET_STATUS_QUEUED_FOR_TRANSFORMATION:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Queued for Transformation\n");
            break;
        default:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Unknown\n");
            break;
        }
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tDrive Count: ");
        if (config->bDriveCount > 0xF0)
        {
            switch (config->bDriveCount)
            {
            case CSMI_SAS_RAID_DRIVE_COUNT_TOO_BIG:
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Too Big\n");
                break;
            case CSMI_SAS_RAID_DRIVE_COUNT_SUPRESSED:
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Supressed\n");
                break;
            default:
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                       "Unknown reserved value - %" CPRIX8 "h\n", config->bDriveCount);
                break;
            }
        }
        else
        {
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "%" CPRIu8 "\n",
                                                   config->bDriveCount);
        }
        // Use DataType to switch between what was reported back
        // this is being checked since failure code and change count were added later
        if (!is_Config_Last_20B_Empty(config))
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tFailure Code: ");
            print_CSMI_RAID_Failure_Code(config->uFailureCode);
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tChange Count: %" CPRIu32 "\n",
                                                   config->uChangeCount);
        }
        bool driveDataValid = true;
        // If an ASCII character is in the bDataType offset, this is Intel's driver
        // at some point, need to switch to using CSMI version information....somehow
        // driverInfo.Information.usCSMIMajorRevision > 0 || driverInfo.Information.usCSMIMinorRevision > 81
        if (!safe_isascii(config->bDataType))
        {
            switch (config->bDataType)
            {
            case CSMI_SAS_RAID_DATA_DRIVES:
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "RAID Drive Data\n");
                break;
            case CSMI_SAS_RAID_DATA_DEVICE_ID:
                // TODO: Print this out...device identification VPD page
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                             "Device ID (Debug info not supported at this time)\n");
                driveDataValid = false;
                break;
            case CSMI_SAS_RAID_DATA_ADDITIONAL_DATA:
                // TODO: Print this out
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                             "Additional Data (Debug info not supported at this time)\n");
                driveDataValid = false;
                break;
            default:
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Unknown data type.\n");
                driveDataValid = false;
                break;
            }
        }
        if (driveDataValid)
        {
            if (config->bDriveCount < 0xF1)
            {
                uint32_t totalDrives =
                    C_CAST(uint32_t, (configLength - UINT32_C(36)) /
                                         sizeof(CSMI_SAS_RAID_DRIVES)); // 36 bytes prior to drive data
                for (uint32_t iter = UINT32_C(0); iter < totalDrives && iter < config->bDriveCount; ++iter)
                {
                    DECLARE_ZERO_INIT_ARRAY(char, model, 41);
                    DECLARE_ZERO_INIT_ARRAY(char, firmware, 9);
                    DECLARE_ZERO_INIT_ARRAY(char, serialNumber, 41);
                    M_IGNORE_SAFE_ERRNO_CALL(
                        safe_memcpy(model, SIZE_OF_STACK_ARRAY(model), config->Drives[iter].bModel, 40),
                        "Always copies MN into array 1 larger that is null terminated");
                    M_IGNORE_SAFE_ERRNO_CALL(
                        safe_memcpy(firmware, SIZE_OF_STACK_ARRAY(firmware), config->Drives[iter].bFirmware, 8),
                        "Always copies FW into array 1 larger that is null terminated");
                    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(serialNumber, SIZE_OF_STACK_ARRAY(serialNumber),
                                                         config->Drives[iter].bSerialNumber, 40),
                                             "Always copies SN into array 1 larger that is null terminated");
                    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                           "\t----RAID Drive %" PRIu32 "----\n", iter);
                    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tModel #: %s\n",
                                                           model);
                    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tFirmware: %s\n",
                                                           firmware);
                    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSerial #: %s\n",
                                                           serialNumber);
                    print_tDevice_Verbose_Formatted_String(
                        device, VERBOSITY_COMMAND_VERBOSE,
                        "\t\tSAS Address: %02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8
                        "%02" CPRIX8 "%02" CPRIX8 "h\n",
                        config->Drives[iter].bSASAddress[0], config->Drives[iter].bSASAddress[1],
                        config->Drives[iter].bSASAddress[2], config->Drives[iter].bSASAddress[3],
                        config->Drives[iter].bSASAddress[4], config->Drives[iter].bSASAddress[5],
                        config->Drives[iter].bSASAddress[6], config->Drives[iter].bSASAddress[7]);
                    print_tDevice_Verbose_Formatted_String(
                        device, VERBOSITY_COMMAND_VERBOSE,
                        "\t\tSAS LUN: %02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8
                        "%02" CPRIX8 "%02" CPRIX8 "h\n",
                        config->Drives[iter].bSASLun[0], config->Drives[iter].bSASLun[1],
                        config->Drives[iter].bSASLun[2], config->Drives[iter].bSASLun[3],
                        config->Drives[iter].bSASLun[4], config->Drives[iter].bSASLun[5],
                        config->Drives[iter].bSASLun[6], config->Drives[iter].bSASLun[7]);
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tDrive Status: ");
                    switch (config->Drives[iter].bDriveStatus)
                    {
                    case CSMI_SAS_DRIVE_STATUS_OK:
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "OK\n");
                        break;
                    case CSMI_SAS_DRIVE_STATUS_REBUILDING:
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Rebuilding\n");
                        break;
                    case CSMI_SAS_DRIVE_STATUS_FAILED:
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Failed\n");
                        break;
                    case CSMI_SAS_DRIVE_STATUS_DEGRADED:
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Degraded\n");
                        break;
                    case CSMI_SAS_DRIVE_STATUS_OFFLINE:
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Offline\n");
                        break;
                    case CSMI_SAS_DRIVE_STATUS_QUEUED_FOR_REBUILD:
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Queued for Rebuild\n");
                        break;
                    default:
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Unknown\n");
                        break;
                    }
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tDrive Usage: ");
                    switch (config->Drives[iter].bDriveUsage)
                    {
                    case CSMI_SAS_DRIVE_CONFIG_NOT_USED:
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Not Used\n");
                        break;
                    case CSMI_SAS_DRIVE_CONFIG_MEMBER:
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Member\n");
                        break;
                    case CSMI_SAS_DRIVE_CONFIG_SPARE:
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Spare\n");
                        break;
                    case CSMI_SAS_DRIVE_CONFIG_SPARE_ACTIVE:
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Spare - Active\n");
                        break;
                    case CSMI_SAS_DRIVE_CONFIG_SRT_CACHE: // Unique to Intel!
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SRT Cache\n");
                        break;
                    case CSMI_SAS_DRIVE_CONFIG_SRT_DATA: // Unique to Intel!
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SRT Data\n");
                        break;
                    default:
                        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                               "Unknown - %" CPRIu8 "\n",
                                                               config->Drives[iter].bDriveUsage);
                        break;
                    }
                    // end of original RAID drive data in spec. Check if empty
                    size_t previouslyReservedBytes =
                        sizeof(CSMI_SAS_RAID_DRIVES) - offsetof(CSMI_SAS_RAID_DRIVES, usBlockSize);
                    // original spec says 22 reserved bytes, however I count 30 more bytes to check...-TJE
                    if (!is_Empty(&config->Drives[iter], previouslyReservedBytes))
                    {
                        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                               "\t\tBlock Size: %" CPRIu16 "\n",
                                                               config->Drives[iter].usBlockSize);
                        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tDrive Type: ");
                        switch (config->Drives[iter].bDriveType)
                        {
                        case CSMI_SAS_DRIVE_TYPE_UNKNOWN:
                            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Unknown\n");
                            break;
                        case CSMI_SAS_DRIVE_TYPE_SINGLE_PORT_SAS:
                            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Single Port SAS\n");
                            break;
                        case CSMI_SAS_DRIVE_TYPE_DUAL_PORT_SAS:
                            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Dual Port SAS\n");
                            break;
                        case CSMI_SAS_DRIVE_TYPE_SATA:
                            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SATA\n");
                            break;
                        case CSMI_SAS_DRIVE_TYPE_SATA_PS:
                            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SATA Port Selector\n");
                            break;
                        case CSMI_SAS_DRIVE_TYPE_OTHER:
                            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Other\n");
                            break;
                        default:
                            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                                   "Unknown - %" CPRIu8 "\n",
                                                                   config->Drives[iter].bDriveType);
                            break;
                        }
                        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                               "\t\tDrive Index: %" CPRIu32 "\n",
                                                               config->Drives[iter].uDriveIndex);
                        print_tDevice_Verbose_Formatted_String(
                            device, VERBOSITY_COMMAND_VERBOSE, "\t\tTotal User Blocks: %" PRIu64 "\n",
                            M_DWordsTo8ByteValue(config->Drives[iter].ulTotalUserBlocks.uHighPart,
                                                 config->Drives[iter].ulTotalUserBlocks.uLowPart));
                    }
                }
            }
        }
    }
}

// example RAID config output from different drives:

// AMD Rcraid:
//====CSMI RAID Configuration====
//	RAID Set Index: 0 <- non-raid individual drive
//	Capacity (MB): 122104
//	Stripe Size (KB): 0
//	RAID Type: Other
//	Status: OK
//	Drive Count: 1
//	----RAID Drive 0----
//		Model #:
//		Firmware:
//		Serial #:
//		SAS Address: 0000000000000000h
//		SAS LUN: 0000000000000000h
//		Drive Status: OK
//		Drive Usage: Member
//		Block Size: 512
//		Drive Type: SATA
//		Drive Index: 1
//		Total User Blocks: 0
//====CSMI RAID Configuration====
//	RAID Set Index: 1 <-raid 1 of 2 drives
//	Capacity (MB): 17165814
//	Stripe Size (KB): 0
//	RAID Type: 1
//	Status: OK
//	Drive Count: 2
//	----RAID Drive 0----
//		Model #:
//		Firmware:
//		Serial #:
//		SAS Address: 0000000000000000h
//		SAS LUN: 0000000000000000h
//		Drive Status: OK
//		Drive Usage: Member
//		Block Size: 512
//		Drive Type: SATA
//		Drive Index: 0
//		Total User Blocks: 0
//	----RAID Drive 1----
//		Model #:
//		Firmware:
//		Serial #:
//		SAS Address: 0000000000000000h
//		SAS LUN: 0000000000000000h
//		Drive Status: OK
//		Drive Usage: Member
//		Block Size: 512
//		Drive Type: SATA
//		Drive Index: 2
//		Total User Blocks: 0
//====CSMI RAID Configuration====
//	RAID Set Index: 2 <-appears to be duplicate of index 1 for some reason
//	Capacity (MB): 17165814
//	Stripe Size (KB): 0
//	RAID Type: 1
//	Status: OK
//	Drive Count: 2
//	----RAID Drive 0----
//		Model #:
//		Firmware:
//		Serial #:
//		SAS Address: 0000000000000000h
//		SAS LUN: 0000000000000000h
//		Drive Status: OK
//		Drive Usage: Member
//		Block Size: 512
//		Drive Type: SATA
//		Drive Index: 0
//		Total User Blocks: 0
//	----RAID Drive 1----
//		Model #:
//		Firmware:
//		Serial #:
//		SAS Address: 0000000000000000h
//		SAS LUN: 0000000000000000h
//		Drive Status: OK
//		Drive Usage: Member
//		Block Size: 512
//		Drive Type: SATA
//		Drive Index: 2
//		Total User Blocks: 0

// Intel isStorE:
//====CSMI RAID Configuration====
//	RAID Set Index: 0 <- raid of 2 drives
//	Capacity (MB): 16308008
//	Stripe Size (KB): 64
//	RAID Type: 1
//	Status: OK
//	Drive Count: 2
//	Failure Code: 0
//	Change Count: 0
//	----RAID Drive 0----
//		Model #: ST18000NM000J-2TV103
//		Firmware: SN02
//		Serial #:             WR507HEG
//		SAS Address: 0000040400000000h
//		SAS LUN: 0000000000000000h
//		Drive Status: OK
//		Drive Usage: Member
//	----RAID Drive 1----
//		Model #: ST18000NM000J-2TV103
//		Firmware: SN02
//		Serial #:             WR5081B1
//		SAS Address: 0000050500000000h
//		SAS LUN: 0000000000000000h
//		Drive Status: OK
//		Drive Usage: Member

// NOTE: This buffer should be allocated as sizeof(CSMI_SAS_RAID_CONFIG_BUFFER) + (raidInfo.uMaxDrivesPerSet *
// sizeof(CSMI_SAS_RAID_DRIVES)) at minimum. If the device identification VPD page is returned instead, it may be longer
//       RAID set index must be lower than the number of raid sets listed as supported by RAID INFO
// NOTE: Dataype field may not be supported depending on which version of CSMI is supported. Intel RST will not support
// this.
OPENSEA_TRANSPORT_API eReturnValues csmi_Get_RAID_Config(CSMI_HANDLE                  deviceHandle,
                                                         uint32_t                     controllerNumber,
                                                         PCSMI_SAS_RAID_CONFIG_BUFFER raidConfigBuffer,
                                                         uint32_t                     raidConfigBufferTotalSize,
                                                         uint32_t                     raidSetIndex,
                                                         uint8_t                      dataType,
                                                         const tDevice* M_NULLABLE    device)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    M_INITIALIZE_STRUCTURE(raidConfigBuffer, raidConfigBufferTotalSize);

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = raidConfigBuffer;
    ioIn.ioctlBufferSize  = raidConfigBufferTotalSize;
    ioIn.dataLength       = C_CAST(uint32_t, raidConfigBufferTotalSize - sizeof(IOCTL_HEADER));
    ioIn.ioctlCode        = CC_CSMI_SAS_GET_RAID_CONFIG;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_READ;
    ioIn.timeoutInSeconds = CSMI_RAID_TIMEOUT;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_RAID_SIGNATURE, safe_strlen(CSMI_RAID_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    raidConfigBuffer->Configuration.uRaidSetIndex = raidSetIndex;
    raidConfigBuffer->Configuration.bDataType =
        dataType; // NOTE: This may only be implemented on SOME CSMI implementations. Not supported by Intel RST as they
                  // only support up to .77 changes, but this is a newer field.

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Get RAID Config\n");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(raidConfigBuffer->IoctlHeader.ReturnCode);
        print_CSMI_RAID_Config(device, &raidConfigBuffer->Configuration,
                               C_CAST(uint32_t, raidConfigBufferTotalSize - sizeof(IOCTL_HEADER)));
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Get RAID Config\n", ret);

    return ret;
}

// Get RAID Features

static void print_CSMI_RAID_Features(const tDevice* M_NULLABLE device, PCSMI_SAS_RAID_FEATURES features)
{
    if (features)
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n====CSMI RAID Features====\n");
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tFeatures:\n");
        if (features->uFeatures & CSMI_SAS_RAID_FEATURE_TRANSFORMATION)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tTransformational\n");
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tDefault Transform Priority:\n");
            if (features->bDefaultTransformPriority == CSMI_SAS_PRIORITY_UNCHANGED)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tUnchanged\n");
            }
            if (features->bDefaultTransformPriority == CSMI_SAS_PRIORITY_AUTO)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tAuto\n");
            }
            if (features->bDefaultTransformPriority == CSMI_SAS_PRIORITY_OFF)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tOff\n");
            }
            if (features->bDefaultTransformPriority == CSMI_SAS_PRIORITY_LOW)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tLow\n");
            }
            if (features->bDefaultTransformPriority == CSMI_SAS_PRIORITY_MEDIUM)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tMedium\n");
            }
            if (features->bDefaultTransformPriority == CSMI_SAS_PRIORITY_HIGH)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tHigh\n");
            }
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tTransform Priority:\n");
            if (features->bTransformPriority == CSMI_SAS_PRIORITY_UNCHANGED)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tUnchanged\n");
            }
            if (features->bTransformPriority == CSMI_SAS_PRIORITY_AUTO)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tAuto\n");
            }
            if (features->bTransformPriority == CSMI_SAS_PRIORITY_OFF)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tOff\n");
            }
            if (features->bTransformPriority == CSMI_SAS_PRIORITY_LOW)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tLow\n");
            }
            if (features->bTransformPriority == CSMI_SAS_PRIORITY_MEDIUM)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tMedium\n");
            }
            if (features->bTransformPriority == CSMI_SAS_PRIORITY_HIGH)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tHigh\n");
            }
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tRAID Set Transformational Rules:\n");
            if (features->uRaidSetTransformationRules & CSMI_SAS_RAID_RULE_AVAILABLE_MEMORY)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tAvailable Memory\n");
            }
            if (features->uRaidSetTransformationRules & CSMI_SAS_RAID_RULE_OVERLAPPED_EXTENTS)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tOverlapped Extents\n");
            }
        }
        if (features->uFeatures & CSMI_SAS_RAID_FEATURE_REBUILD)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tRebuild\n");
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tDefault Rebuild Priority:\n");
            if (features->bDefaultRebuildPriority == CSMI_SAS_PRIORITY_UNCHANGED)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tUnchanged\n");
            }
            if (features->bDefaultRebuildPriority == CSMI_SAS_PRIORITY_AUTO)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tAuto\n");
            }
            if (features->bDefaultRebuildPriority == CSMI_SAS_PRIORITY_OFF)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tOff\n");
            }
            if (features->bDefaultRebuildPriority == CSMI_SAS_PRIORITY_LOW)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tLow\n");
            }
            if (features->bDefaultRebuildPriority == CSMI_SAS_PRIORITY_MEDIUM)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tMedium\n");
            }
            if (features->bDefaultRebuildPriority == CSMI_SAS_PRIORITY_HIGH)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tHigh\n");
            }
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tRebuild Priority:\n");
            if (features->bRebuildPriority == CSMI_SAS_PRIORITY_UNCHANGED)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tUnchanged\n");
            }
            if (features->bRebuildPriority == CSMI_SAS_PRIORITY_AUTO)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tAuto\n");
            }
            if (features->bRebuildPriority == CSMI_SAS_PRIORITY_OFF)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tOff\n");
            }
            if (features->bRebuildPriority == CSMI_SAS_PRIORITY_LOW)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tLow\n");
            }
            if (features->bRebuildPriority == CSMI_SAS_PRIORITY_MEDIUM)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tMedium\n");
            }
            if (features->bRebuildPriority == CSMI_SAS_PRIORITY_HIGH)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tHigh\n");
            }
        }
        if (features->uFeatures & CSMI_SAS_RAID_FEATURE_SPLIT_MIRROR)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSplit Mirror\n");
        }
        if (features->uFeatures & CSMI_SAS_RAID_FEATURE_MERGE_MIRROR)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tMerge Mirror\n");
        }
        if (features->uFeatures & CSMI_SAS_RAID_FEATURE_LUN_RENUMBER)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tLUN Renumber\n");
        }
        if (features->uFeatures & CSMI_SAS_RAID_FEATURE_SURFACE_SCAN)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSurface Scan\n");
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tDefault Surface Scan Priority:\n");
            if (features->bDefaultSurfaceScanPriority == CSMI_SAS_PRIORITY_UNCHANGED)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tUnchanged\n");
            }
            if (features->bDefaultSurfaceScanPriority == CSMI_SAS_PRIORITY_AUTO)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tAuto\n");
            }
            if (features->bDefaultSurfaceScanPriority == CSMI_SAS_PRIORITY_OFF)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tOff\n");
            }
            if (features->bDefaultSurfaceScanPriority == CSMI_SAS_PRIORITY_LOW)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tLow\n");
            }
            if (features->bDefaultSurfaceScanPriority == CSMI_SAS_PRIORITY_MEDIUM)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tMedium\n");
            }
            if (features->bDefaultSurfaceScanPriority == CSMI_SAS_PRIORITY_HIGH)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tHigh\n");
            }
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSurface Scan Priority:\n");
            if (features->bSurfaceScanPriority == CSMI_SAS_PRIORITY_UNCHANGED)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tUnchanged\n");
            }
            if (features->bSurfaceScanPriority == CSMI_SAS_PRIORITY_AUTO)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tAuto\n");
            }
            if (features->bSurfaceScanPriority == CSMI_SAS_PRIORITY_OFF)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tOff\n");
            }
            if (features->bSurfaceScanPriority == CSMI_SAS_PRIORITY_LOW)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tLow\n");
            }
            if (features->bSurfaceScanPriority == CSMI_SAS_PRIORITY_MEDIUM)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tMedium\n");
            }
            if (features->bSurfaceScanPriority == CSMI_SAS_PRIORITY_HIGH)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tHigh\n");
            }
        }
        if (features->uFeatures & CSMI_SAS_RAID_FEATURE_SPARES_SHARED)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSpares Shared\n");
        }
        // TODO: Check reserved features 32bytes
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tRAID Type Description(s):\n");
        for (uint8_t raidTypeIter = UINT8_C(0); raidTypeIter < 24; ++raidTypeIter)
        {
            if (!is_Empty(&features->RaidType[raidTypeIter], sizeof(CSMI_SAS_RAID_TYPE_DESCRIPTION)))
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tRAID Type: ");
                // bRaidType
                print_CSMI_RaidType(features->RaidType[raidTypeIter].bRaidType);
                // uSupportedStripeSizeMap
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                       "Supported Stripe Size Map: %" CPRIu32 "\n",
                                                       features->RaidType[raidTypeIter].uSupportedStripeSizeMap);
            }
        }
        // Cache ratios supported. 104 possible, some special values

        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tChange Count: %" CPRIu32 "\n",
                                               features->uChangeCount);
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tFailure Code: ");
        print_CSMI_RAID_Failure_Code(features->uFailureCode);
    }
}

OPENSEA_TRANSPORT_API eReturnValues csmi_Get_RAID_Features(CSMI_HANDLE                              deviceHandle,
                                                           uint32_t                                 controllerNumber,
                                                           PCSMI_SAS_RAID_FEATURES_BUFFER M_NONNULL raidFeaturesBuffer,
                                                           const tDevice* M_NULLABLE                device)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    M_INITIALIZE_STRUCTURE(raidFeaturesBuffer, sizeof(CSMI_SAS_RAID_FEATURES_BUFFER));

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = raidFeaturesBuffer;
    ioIn.ioctlBufferSize  = sizeof(CSMI_SAS_RAID_FEATURES_BUFFER);
    ioIn.dataLength       = C_CAST(uint32_t, sizeof(CSMI_SAS_RAID_FEATURES_BUFFER) - sizeof(IOCTL_HEADER));
    ioIn.ioctlCode        = CC_CSMI_SAS_GET_RAID_FEATURES;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_READ;
    ioIn.timeoutInSeconds = CSMI_RAID_TIMEOUT;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_RAID_SIGNATURE, safe_strlen(CSMI_RAID_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Get RAID Features\n");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(raidFeaturesBuffer->IoctlHeader.ReturnCode);
        print_CSMI_RAID_Features(device, &raidFeaturesBuffer->Information);
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Get RAID Features\n", ret);

    return ret;
}

// TODO:
//       Set RAID Control
//       Get RAID Element
//       Set RAID Operation

static void print_CSMI_Port_Protocol(const tDevice* M_NULLABLE device, uint8_t portProtocol)
{
    bool needComma = false;
    if (portProtocol & CSMI_SAS_PROTOCOL_SATA)
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SATA");
        needComma = true;
    }
    if (portProtocol & CSMI_SAS_PROTOCOL_SMP)
    {
        if (needComma)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, ", ");
        }
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SMP");
        needComma = true;
    }
    if (portProtocol & CSMI_SAS_PROTOCOL_STP)
    {
        if (needComma)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, ", ");
        }
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "STP");
        needComma = true;
    }
    if (portProtocol & CSMI_SAS_PROTOCOL_SSP)
    {
        if (needComma)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, ", ");
        }
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SSP");
        needComma = true;
    }
    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n");
}

static void print_CSMI_SAS_Identify(const tDevice* M_NULLABLE device, PCSMI_SAS_IDENTIFY identify)
{
    if (identify)
    {
        // everything printed with 3 tabs to fit with print function below since this is only used by Phy info data
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tDevice Type: ");
        switch (identify->bDeviceType)
        {
        case CSMI_SAS_PHY_UNUSED:
            print_str("Unused or No Device Attached\n");
            break;
        case CSMI_SAS_END_DEVICE:
            print_str("End Device\n");
            break;
        case CSMI_SAS_EDGE_EXPANDER_DEVICE:
            print_str("Edge Expander Device\n");
            break;
        case CSMI_SAS_FANOUT_EXPANDER_DEVICE:
            print_str("Fanout Expander Device\n");
            break;
        default:
            print_str("Unknown\n");
            break;
        }
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tRestricted: %02" CPRIX8 "h\n",
                                               identify->bRestricted);
        print_str("\t\t\tInitiator Port Protocol: ");
        print_CSMI_Port_Protocol(device, identify->bInitiatorPortProtocol);
        print_str("\t\t\tTarget Port Protocol: ");
        print_CSMI_Port_Protocol(device, identify->bTargetPortProtocol);
        print_tDevice_Verbose_Formatted_String(
            device, VERBOSITY_COMMAND_VERBOSE,
            "\t\t\tRestricted 2: %02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8
            "%02" CPRIX8 "%02" CPRIX8 "h\n",
            identify->bRestricted2[0], identify->bRestricted2[1], identify->bRestricted2[2], identify->bRestricted2[3],
            identify->bRestricted2[4], identify->bRestricted2[5], identify->bRestricted2[6], identify->bRestricted2[7]);
        print_tDevice_Verbose_Formatted_String(
            device, VERBOSITY_COMMAND_VERBOSE,
            "\t\t\tSAS Address: %02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8
            "%02" CPRIX8 "%02" CPRIX8 "h\n",
            identify->bSASAddress[0], identify->bSASAddress[1], identify->bSASAddress[2], identify->bSASAddress[3],
            identify->bSASAddress[4], identify->bSASAddress[5], identify->bSASAddress[6], identify->bSASAddress[7]);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tPhy Identifier: %" CPRIu8 "\n",
                                               identify->bPhyIdentifier);
        print_str("\t\t\tSignal Class: ");
        switch (identify->bSignalClass)
        {
        case CSMI_SAS_SIGNAL_CLASS_UNKNOWN:
            print_str("Unknown\n");
            break;
        case CSMI_SAS_SIGNAL_CLASS_DIRECT:
            print_str("Direct\n");
            break;
        case CSMI_SAS_SIGNAL_CLASS_SERVER:
            print_str("Server\n");
            break;
        case CSMI_SAS_SIGNAL_CLASS_ENCLOSURE:
            print_str("Enclosure\n");
            break;
        default:
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Unknown - %" CPRIX8 "h\n",
                                                   identify->bSignalClass);
            break;
        }
    }
}

static void print_CSMI_Link_Rate(const tDevice* M_NULLABLE device, uint8_t linkRate)
{
    // low nibble is rate. High nibble is flags
    switch (M_Nibble0(linkRate))
    {
    case CSMI_SAS_LINK_RATE_UNKNOWN:
        print_str("Unknown\n");
        break;
    case CSMI_SAS_PHY_DISABLED:
        print_str("Phy Disabled\n");
        break;
    case CSMI_SAS_LINK_RATE_FAILED:
        print_str("Link Rate Failed\n");
        break;
    case CSMI_SAS_SATA_SPINUP_HOLD:
        print_str("SATA Spinup Hold\n");
        break;
    case CSMI_SAS_SATA_PORT_SELECTOR:
        print_str("SATA Port Selector\n");
        break;
    case CSMI_SAS_LINK_RATE_1_5_GBPS:
        print_str("1.5 Gb/s\n");
        break;
    case CSMI_SAS_LINK_RATE_3_0_GBPS:
        print_str("3.0 Gb/s\n");
        break;
    case CSMI_SAS_LINK_RATE_6_0_GBPS:
        print_str("6.0 Gb/s\n");
        break;
    case CSMI_SAS_LINK_RATE_12_0_GBPS:
        print_str("12.0 Gb/s\n");
        break;
    default:
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Unknown - %02" CPRIX8 "h\n",
                                               linkRate);
        break;
    }
    // now review known flags
    if (linkRate & CSMI_SAS_LINK_VIRTUAL)
    {
        print_str("\tVirtual link rate\n");
    }
}

static void print_CSMI_Phy_Info(const tDevice* M_NULLABLE device, PCSMI_SAS_PHY_INFO phyInfo)
{
    if (phyInfo)
    {
        print_str("\n====CSMI Phy Info====\n");
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tNumber Of Phys: %" CPRIu8 "\n",
                                               phyInfo->bNumberOfPhys);
        for (uint8_t phyIter = UINT8_C(0); phyIter < phyInfo->bNumberOfPhys && phyIter < 32; ++phyIter)
        {
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t----Phy %" CPRIu8 "----\n",
                                                   phyIter);
            print_str("\t\tIdentify:\n");
            print_CSMI_SAS_Identify(device, &phyInfo->Phy[phyIter].Identify);
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                   "\t\tPort Identifier: %" CPRIu8 "\n",
                                                   phyInfo->Phy[phyIter].bPortIdentifier);
            print_str("\t\tNegotiated Link Rate: ");
            print_CSMI_Link_Rate(device, phyInfo->Phy[phyIter].bNegotiatedLinkRate);
            print_str("\t\tMinimum Link Rate: ");
            print_CSMI_Link_Rate(device, phyInfo->Phy[phyIter].bMinimumLinkRate);
            print_str("\t\tMaximum Link Rate: ");
            print_CSMI_Link_Rate(device, phyInfo->Phy[phyIter].bMaximumLinkRate);
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                   "\t\tPhy Change Count: %" CPRIu8 "\n",
                                                   phyInfo->Phy[phyIter].bPhyChangeCount);
            print_str("\t\tAuto Discover: ");
            switch (phyInfo->Phy[phyIter].bAutoDiscover)
            {
            case CSMI_SAS_DISCOVER_NOT_SUPPORTED:
                print_str("Not Supported\n");
                break;
            case CSMI_SAS_DISCOVER_NOT_STARTED:
                print_str("Not Started\n");
                break;
            case CSMI_SAS_DISCOVER_IN_PROGRESS:
                print_str("In Progress\n");
                break;
            case CSMI_SAS_DISCOVER_COMPLETE:
                print_str("Complete\n");
                break;
            case CSMI_SAS_DISCOVER_ERROR:
                print_str("Error\n");
                break;
            default:
                print_str("Unknown\n");
                break;
            }
            print_str("\t\tPhy Features: ");
            if (phyInfo->Phy[phyIter].bPhyFeatures == 0)
            {
                print_str("None");
            }
            else
            {
                if (phyInfo->Phy[phyIter].bPhyFeatures & CSMI_SAS_PHY_VIRTUAL_SMP)
                {
                    print_str("Virtual SMP");
                }
            }
            print_str("\n");
            print_str("\t\tAttached:\n");
            print_CSMI_SAS_Identify(device, &phyInfo->Phy[phyIter].Attached);
            print_str("\n");
        }
    }
}

// NOTE: AMD's rcraid driver seems to treat non-raid drives slightly different in the phy info output. In the case I
// observed, the raid drives were in the phy info, but the
//       non-RAID drive was not shown here at all. However in the RAID IOCTLs, it does show as a separate single drive
//       raid (but no MN or SN info to match to it). So it does not appear possible to issue a CSMI passthrough command
//       to non-raid drives. This is completely opposite of what the Intel drivers do. Intel's drivers show every drive
//       attached, RAID or non-RAID in the phy info. This may be something we want to detect in the future to reduce the
//       number of IOCTLs sent, but for now, it works ok. We can optimize this more later. -TJE

// Below are some sample outputs of the Phy Info:

// AMD rcraid:
//====CSMI Phy Info====
//	Number Of Phys: 2
//	----Phy 0----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA, SMP, STP, SSP
//			Target Port Protocol: SATA, SMP, STP, SSP
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//		Port Identifier: 0
//		Negotiated Link Rate: 6.0 Gb/s
//		Minimum Link Rate: 6.0 Gb/s
//		Maximum Link Rate: 6.0 Gb/s
//		Phy Change Count: 0
//		Auto Discover: Complete
//		Phy Features: Virtual SMP
//		Attached:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA, SMP, STP, SSP
//			Target Port Protocol: SATA, SMP, STP, SSP
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 1----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA, SMP, STP, SSP
//			Target Port Protocol: SATA, SMP, STP, SSP
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 1
//			Signal Class: Unknown
//		Port Identifier: 5
//		Negotiated Link Rate: 6.0 Gb/s
//		Minimum Link Rate: 6.0 Gb/s
//		Maximum Link Rate: 6.0 Gb/s
//		Phy Change Count: 0
//		Auto Discover: Complete
//		Phy Features: Virtual SMP
//		Attached:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA, SMP, STP, SSP
//			Target Port Protocol: SATA, SMP, STP, SSP
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown

// Intel iaStorE - 7.7.0.1260
//====CSMI Phy Info====
//	Number Of Phys: 8
//	----Phy 0----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA, SMP, STP, SSP
//			Target Port Protocol:
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//		Port Identifier: 0
//		Negotiated Link Rate: Unknown
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: Unknown
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: Unused or No Device Attached
//			Restricted: 00h
//			Initiator Port Protocol:
//			Target Port Protocol: SATA, SMP, STP, SSP
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 1----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA, SMP, STP, SSP
//			Target Port Protocol:
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 1
//			Signal Class: Unknown
//		Port Identifier: 1
//		Negotiated Link Rate: Unknown
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: Unknown
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: Unused or No Device Attached
//			Restricted: 00h
//			Initiator Port Protocol:
//			Target Port Protocol: SATA, SMP, STP, SSP
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000010000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 2----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA, SMP, STP, SSP
//			Target Port Protocol:
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 2
//			Signal Class: Unknown
//		Port Identifier: 2
//		Negotiated Link Rate: Unknown
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: Unknown
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: Unused or No Device Attached
//			Restricted: 00h
//			Initiator Port Protocol:
//			Target Port Protocol: SATA, SMP, STP, SSP
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000020000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 3----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA, SMP, STP, SSP
//			Target Port Protocol:
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 3
//			Signal Class: Unknown
//		Port Identifier: 3
//		Negotiated Link Rate: Unknown
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: Unknown
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: Unused or No Device Attached
//			Restricted: 00h
//			Initiator Port Protocol:
//			Target Port Protocol: SATA, SMP, STP, SSP
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000030000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 4----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA, SMP, STP, SSP
//			Target Port Protocol:
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 4
//			Signal Class: Unknown
//		Port Identifier: 4
//		Negotiated Link Rate: 6.0 Gb/s
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: 6.0 Gb/s
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol:
//			Target Port Protocol: SATA, SMP, STP, SSP
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000040000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 5----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA, SMP, STP, SSP
//			Target Port Protocol:
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 5
//			Signal Class: Unknown
//		Port Identifier: 5
//		Negotiated Link Rate: 6.0 Gb/s
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: 6.0 Gb/s
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol:
//			Target Port Protocol: SATA, SMP, STP, SSP
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000050000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 6----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA, SMP, STP, SSP
//			Target Port Protocol:
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 6
//			Signal Class: Unknown
//		Port Identifier: 6
//		Negotiated Link Rate: Unknown
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: Unknown
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: Unused or No Device Attached
//			Restricted: 00h
//			Initiator Port Protocol:
//			Target Port Protocol: SATA, SMP, STP, SSP
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000060000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 7----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA, SMP, STP, SSP
//			Target Port Protocol:
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 7
//			Signal Class: Unknown
//		Port Identifier: 7
//		Negotiated Link Rate: Unknown
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: Unknown
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: Unused or No Device Attached
//			Restricted: 00h
//			Initiator Port Protocol:
//			Target Port Protocol: SATA, SMP, STP, SSP
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000070000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown

// Intel iaStorAC phy info:
//====CSMI Phy Info====
//	Number Of Phys: 8
//	----Phy 0----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA
//			Target Port Protocol: Unknown
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//		Port Identifier: 0
//		Negotiated Link Rate: 6.0 Gb/s
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: 6.0 Gb/s
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: Unknown
//			Target Port Protocol: SATA
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 1----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA
//			Target Port Protocol: Unknown
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 1
//			Signal Class: Unknown
//		Port Identifier: 1
//		Negotiated Link Rate: 6.0 Gb/s
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: 6.0 Gb/s
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: Unknown
//			Target Port Protocol: SATA
//			Restricted 2: 0000000000000000h
//			SAS Address: 0001000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 2----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA
//			Target Port Protocol: Unknown
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 2
//			Signal Class: Unknown
//		Port Identifier: 2
//		Negotiated Link Rate: Unknown
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: 6.0 Gb/s
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: Unused or No Device Attached
//			Restricted: 00h
//			Initiator Port Protocol: Unknown
//			Target Port Protocol: SATA
//			Restricted 2: 0000000000000000h
//			SAS Address: 0002000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 3----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA
//			Target Port Protocol: Unknown
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 3
//			Signal Class: Unknown
//		Port Identifier: 3
//		Negotiated Link Rate: Unknown
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: 6.0 Gb/s
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: Unused or No Device Attached
//			Restricted: 00h
//			Initiator Port Protocol: Unknown
//			Target Port Protocol: SATA
//			Restricted 2: 0000000000000000h
//			SAS Address: 0003000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 4----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA
//			Target Port Protocol: Unknown
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 4
//			Signal Class: Unknown
//		Port Identifier: 4
//		Negotiated Link Rate: Unknown
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: 6.0 Gb/s
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: Unused or No Device Attached
//			Restricted: 00h
//			Initiator Port Protocol: Unknown
//			Target Port Protocol: SATA
//			Restricted 2: 0000000000000000h
//			SAS Address: 0004000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 5----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA
//			Target Port Protocol: Unknown
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 5
//			Signal Class: Unknown
//		Port Identifier: 5
//		Negotiated Link Rate: Unknown
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: 6.0 Gb/s
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: Unused or No Device Attached
//			Restricted: 00h
//			Initiator Port Protocol: Unknown
//			Target Port Protocol: SATA
//			Restricted 2: 0000000000000000h
//			SAS Address: 0005000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 6----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA
//			Target Port Protocol: Unknown
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 6
//			Signal Class: Unknown
//		Port Identifier: 6
//		Negotiated Link Rate: Unknown
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: 6.0 Gb/s
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: Unused or No Device Attached
//			Restricted: 00h
//			Initiator Port Protocol: Unknown
//			Target Port Protocol: SATA
//			Restricted 2: 0000000000000000h
//			SAS Address: 0006000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown
//
//	----Phy 7----
//		Identify:
//			Device Type: End Device
//			Restricted: 00h
//			Initiator Port Protocol: SATA
//			Target Port Protocol: Unknown
//			Restricted 2: 0000000000000000h
//			SAS Address: 0000000000000000h
//			Phy Identifier: 7
//			Signal Class: Unknown
//		Port Identifier: 7
//		Negotiated Link Rate: Unknown
//		Minimum Link Rate: 1.5 Gb/s
//		Maximum Link Rate: 6.0 Gb/s
//		Phy Change Count: 0
//		Auto Discover: Not Supported
//		Phy Features: None
//		Attached:
//			Device Type: Unused or No Device Attached
//			Restricted: 00h
//			Initiator Port Protocol: Unknown
//			Target Port Protocol: SATA
//			Restricted 2: 0000000000000000h
//			SAS Address: 0007000000000000h
//			Phy Identifier: 0
//			Signal Class: Unknown

// ARCSAS Driver: For some unknown reason this driver needs an additional 484 bytes after the
// sizeof(CSMI_SAS_PHY_INFO_BUFFER) to respond.
//                I do not know why since it's all zeroes in my case, but that may also depend on RAID configuration
//                setup. But this seems to be the minimum number of bytes required for this driver to respond to this
//                IOCTL. It may be some alignment issue or appending extra vendor unique data somewhere.-TJE

// Caller allocated full buffer, then we fill in the rest and send it. Data length not needed since this one is a fixed
// size
M_PARAM_RW(3)
OPENSEA_TRANSPORT_API eReturnValues csmi_Get_Phy_Info(CSMI_HANDLE               deviceHandle,
                                                      uint32_t                  controllerNumber,
                                                      PCSMI_SAS_PHY_INFO_BUFFER phyInfoBuffer,
                                                      const tDevice* M_NULLABLE device)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    uint32_t      phyInfoSize = sizeof(CSMI_SAS_PHY_INFO_BUFFER) +
                           484; // ARCSAS Workaround. Easier to handle by over-allocating as this does not break
                                // compatibility with other drivers. Unknown what extra space is needed for.
    PCSMI_SAS_PHY_INFO_BUFFER temp = safe_malloc(phyInfoSize); // allocating out own internal version to a larger size
    if (temp == M_NULLPTR)
    {
        return MEMORY_FAILURE;
    }
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    M_INITIALIZE_STRUCTURE(temp, phyInfoSize);

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = temp;
    ioIn.ioctlBufferSize  = phyInfoSize;
    ioIn.dataLength       = phyInfoSize - sizeof(IOCTL_HEADER);
    ioIn.ioctlCode        = CC_CSMI_SAS_GET_PHY_INFO;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_READ;
    ioIn.timeoutInSeconds = CSMI_SAS_TIMEOUT;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_SAS_SIGNATURE, safe_strlen(CSMI_SAS_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Get Phy Info");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        M_IGNORE_SAFE_ERRNO_CALL(
            safe_memcpy(phyInfoBuffer, sizeof(CSMI_SAS_PHY_INFO_BUFFER), temp, sizeof(CSMI_SAS_PHY_INFO_BUFFER)),
            "Copying PHY info buffer which is always sized the same");
        ret = csmi_Return_To_OpenSea_Result(phyInfoBuffer->IoctlHeader.ReturnCode);
        print_CSMI_Phy_Info(device, &phyInfoBuffer->Information);
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Get Phy Info\n", ret);
    safe_free_core(M_REINTERPRET_CAST(
        void**, &temp)); // temp holds the passed in phyInfoBuffer and that has already been updated when this succeeds

    return ret;
}

M_PARAM_RW(3)
OPENSEA_TRANSPORT_API eReturnValues csmi_Set_Phy_Info(CSMI_HANDLE                   deviceHandle,
                                                      uint32_t                      controllerNumber,
                                                      PCSMI_SAS_SET_PHY_INFO_BUFFER phyInfoBuffer,
                                                      const tDevice* M_NULLABLE     device)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    explicit_zeroes(
        phyInfoBuffer,
        sizeof(IOCTL_HEADER)); // only clear out the header...caller should setup the changes they want to make

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = phyInfoBuffer;
    ioIn.ioctlBufferSize  = sizeof(CSMI_SAS_SET_PHY_INFO_BUFFER);
    ioIn.dataLength       = sizeof(CSMI_SAS_SET_PHY_INFO_BUFFER) - sizeof(IOCTL_HEADER);
    ioIn.ioctlCode        = CC_CSMI_SAS_SET_PHY_INFO;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_WRITE;
    ioIn.timeoutInSeconds = CSMI_SAS_TIMEOUT;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_SAS_SIGNATURE, safe_strlen(CSMI_SAS_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Set Phy Info");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(phyInfoBuffer->IoctlHeader.ReturnCode);
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Set Phy Info\n", ret);

    return ret;
}

M_PARAM_RW(3)
OPENSEA_TRANSPORT_API eReturnValues csmi_Get_Link_Errors(CSMI_HANDLE                  deviceHandle,
                                                         uint32_t                     controllerNumber,
                                                         PCSMI_SAS_LINK_ERRORS_BUFFER linkErrorsBuffer,
                                                         uint8_t                      phyIdentifier,
                                                         bool                         resetCounts,
                                                         const tDevice* M_NULLABLE    device)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    M_INITIALIZE_STRUCTURE(linkErrorsBuffer, sizeof(CSMI_SAS_LINK_ERRORS_BUFFER));

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = linkErrorsBuffer;
    ioIn.ioctlBufferSize  = sizeof(CSMI_SAS_LINK_ERRORS_BUFFER);
    ioIn.dataLength       = sizeof(CSMI_SAS_LINK_ERRORS_BUFFER) - sizeof(IOCTL_HEADER);
    ioIn.ioctlCode        = CC_CSMI_SAS_GET_LINK_ERRORS;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_READ;
    ioIn.timeoutInSeconds = CSMI_SAS_TIMEOUT;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_SAS_SIGNATURE, safe_strlen(CSMI_SAS_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    linkErrorsBuffer->Information.bPhyIdentifier = phyIdentifier;
    linkErrorsBuffer->Information.bResetCounts   = CSMI_SAS_LINK_ERROR_DONT_RESET_COUNTS;
    if (resetCounts)
    {
        linkErrorsBuffer->Information.bResetCounts = CSMI_SAS_LINK_ERROR_RESET_COUNTS;
    }

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Get Link Errors");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(linkErrorsBuffer->IoctlHeader.ReturnCode);
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Get Link Errors\n", ret);

    return ret;
}

// TODO: SMP Passthrough function

// SSP Passthrough function (just for internal use, other functions should parse tdevice and scsiIoCtx to issue this
typedef struct s_csmiSSPIn
{
    uint8_t phyIdentifier;  // can set CSMI_SAS_USE_PORT_IDENTIFIER
    uint8_t portIdentifier; // can set CSMI_SAS_IGNORE_PORT
    uint8_t connectionRate; // strongly recommend leaving as negotiated
    uint8_t destinationSASAddress[8];
    uint8_t lun[8];
    uint8_t flags; // read, write, unspecified, head of queue, simple, ordered, aca, etc. Must set
                   // read/write/unspecified at minimum. Simple attribute is recommended
    uint8_t  cdbLength;
    uint8_t* cdb;
    uint8_t* ptrData;    // pointer to buffer to use as source for writes. This will be used for reads as well.
    uint32_t dataLength; // length of data to read or write
    uint32_t timeoutSeconds;
} csmiSSPIn, *ptrCsmiSSPIn;

typedef struct s_csmiSSPOut
{
    seatimer_t* sspTimer;        // may be null, but incredibly useful for knowing how long a command took
    uint8_t*    senseDataPtr;    // Should not be null. In case of a drive error, this gives you what happened
    uint32_t    senseDataLength; // length of memory pointed to by senseDataPtr
    uint8_t     connectionStatus;
} csmiSSPOut, *ptrCsmiSSPOut;

static eReturnValues csmi_SSP_Passthrough(CSMI_HANDLE               deviceHandle,
                                          uint32_t                  controllerNumber,
                                          ptrCsmiSSPIn              sspInputs,
                                          ptrCsmiSSPOut             sspOutputs,
                                          const tDevice* M_NULLABLE device)
{
    eReturnValues                 ret = SUCCESS;
    csmiIOin                      ioIn;
    csmiIOout                     ioOut;
    PCSMI_SAS_SSP_PASSTHRU_BUFFER sspPassthrough             = M_NULLPTR;
    uint32_t                      sspPassthroughBufferLength = UINT32_C(0);
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));

    if (!sspInputs || !sspOutputs || !sspInputs->cdb) // NOTE: other validation is done below.
    {
        return BAD_PARAMETER;
    }
    sspPassthroughBufferLength = sizeof(CSMI_SAS_SSP_PASSTHRU_BUFFER) + sspInputs->dataLength;
    sspPassthrough             = C_CAST(PCSMI_SAS_SSP_PASSTHRU_BUFFER,
                                        safe_calloc_aligned(sspPassthroughBufferLength, sizeof(uint8_t), sizeof(void*)));
    if (!sspPassthrough)
    {
        return MEMORY_FAILURE;
    }

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = sspPassthrough;
    ioIn.ioctlBufferSize  = sspPassthroughBufferLength;
    ioIn.dataLength       = C_CAST(uint32_t, sspPassthroughBufferLength - sizeof(IOCTL_HEADER));
    ioIn.ioctlCode        = CC_CSMI_SAS_SSP_PASSTHRU;
    // ioIn.ioctlDirection = CSMI_SAS_DATA_READ;//This is set below, however it may only need to be set one way....will
    // only knwo when testing on linux since this is used there.
    ioIn.timeoutInSeconds = sspInputs->timeoutSeconds;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_SAS_SIGNATURE, safe_strlen(CSMI_SAS_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;
    ioOut.ioctlTimer   = sspOutputs->sspTimer;

    // setup ssp specific parameters
    if (sspInputs->cdbLength > 16)
    {
        if (sspInputs->cdbLength > 40)
        {
            safe_free_aligned_core(C_CAST(void**, &sspPassthrough));
            return OS_COMMAND_NOT_AVAILABLE;
        }
        // copy to cdb, then additional CDB
        M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(sspPassthrough->Parameters.bCDB, 16, sspInputs->cdb, 16),
                                 "Copying CDB which is always 16 bytes so will never go out of bounds");
        M_IGNORE_SAFE_ERRNO_CALL(
            safe_memcpy(sspPassthrough->Parameters.bAdditionalCDB, 24, sspInputs->cdb + 16, sspInputs->cdbLength - 16),
            "Copying additional CDB which is already guarded against overflowing since we check above that total CDB "
            "length is not greater than 40 bytes");
        sspPassthrough->Parameters.bCDBLength = 16;
        sspPassthrough->Parameters.bAdditionalCDBLength =
            C_CAST(uint8_t, (sspInputs->cdbLength - 16) / sizeof(uint32_t)); // this is in dwords according to the spec
    }
    else
    {
        M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(sspPassthrough->Parameters.bCDB, 16, sspInputs->cdb, sspInputs->cdbLength),
                                 "Copying CDB which is always 16 bytes so will never go out of bounds");
        sspPassthrough->Parameters.bCDBLength = sspInputs->cdbLength;
    }

    sspPassthrough->Parameters.bConnectionRate = sspInputs->connectionRate;
    M_IGNORE_SAFE_ERRNO_CALL(
        safe_memcpy(sspPassthrough->Parameters.bDestinationSASAddress, 8, sspInputs->destinationSASAddress, 8),
        "The SAS Address is always 8 bytes so this never fails");
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(sspPassthrough->Parameters.bLun, 8, sspInputs->lun, 8),
                             "The SAS Address is always 8 bytes so this never fails");
    sspPassthrough->Parameters.bPhyIdentifier  = sspInputs->phyIdentifier;
    sspPassthrough->Parameters.bPortIdentifier = sspInputs->portIdentifier;
    sspPassthrough->Parameters.uDataLength     = sspInputs->dataLength;
    sspPassthrough->Parameters.uFlags          = sspInputs->flags;

    if (sspPassthrough->Parameters.uFlags & CSMI_SAS_SSP_WRITE)
    {
        ioIn.ioctlDirection = CSMI_SAS_DATA_WRITE;
        if (sspInputs->ptrData)
        {
            if (0 != safe_memcpy(sspPassthrough->bDataBuffer, sspInputs->dataLength, sspInputs->ptrData,
                                 sspInputs->dataLength))
            {
                safe_free_aligned_core(C_CAST(void**, &sspPassthrough));
                return MEMORY_FAILURE;
            }
        }
        else
        {
            safe_free_aligned_core(C_CAST(void**, &sspPassthrough));
            return BAD_PARAMETER;
        }
    }
    else
    {
        ioIn.ioctlDirection = CSMI_SAS_DATA_READ;
    }

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI SSP Passthrough");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        // The command is still pending, so intentionally do not free sspPassthrough; the kernel may still
        // reference it. -TJE
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(sspPassthrough->IoctlHeader.ReturnCode);
        // if (sspPassthrough->IoctlHeader.ReturnCode == CSMI_SAS_STATUS_SUCCESS)

        // check if response data is present in the status before trying to go any further copying it back
        if (sspPassthrough->Parameters.uFlags & CSMI_SAS_SSP_READ &&
            sspPassthrough->Status.bDataPresent & CSMI_SAS_SSP_RESPONSE_DATA_PRESENT)
        {
            // clear read data ptr first
            explicit_zeroes(sspInputs->ptrData, sspInputs->dataLength);
            if (sspPassthrough->Status.uDataBytes)
            {
                // copy what we got
                if (0 != safe_memcpy(sspInputs->ptrData, sspInputs->dataLength, sspPassthrough->bDataBuffer,
                                     M_Min(sspInputs->dataLength, sspPassthrough->Status.uDataBytes)))
                {
                    safe_free_aligned_core(C_CAST(void**, &sspPassthrough));
                    return MEMORY_FAILURE;
                }
            }
        }
        if (sspPassthrough->Status.bDataPresent & CSMI_SAS_SSP_SENSE_DATA_PRESENT)
        {
            // copy back sense data
            if (sspOutputs->senseDataPtr)
            {
                // clear sense first
                explicit_zeroes(sspOutputs->senseDataPtr, sspOutputs->senseDataLength);
                // now copy what we can
                if (0 != safe_memcpy(sspOutputs->senseDataPtr, sspOutputs->senseDataLength,
                                     sspPassthrough->Status.bResponse,
                                     M_Min(M_BytesTo2ByteValue(sspPassthrough->Status.bResponseLength[0],
                                                               sspPassthrough->Status.bResponseLength[1]),
                                           sspOutputs->senseDataLength)))
                {
                    safe_free_aligned_core(C_CAST(void**, &sspPassthrough));
                    return MEMORY_FAILURE;
                }
            }
        }
        else // no data
        {
            if (sspInputs->ptrData && sspPassthrough->Parameters.uFlags & CSMI_SAS_SSP_READ)
            {
                explicit_zeroes(sspInputs->ptrData, sspInputs->dataLength);
            }
            if (sspOutputs->senseDataPtr)
            {
                explicit_zeroes(sspOutputs->senseDataPtr, sspOutputs->senseDataLength);
            }
        }
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI SSP Passthrough\n", ret);

    safe_free_aligned_core(C_CAST(void**, &sspPassthrough));

    return ret;
}

typedef struct s_csmiSTPIn
{
    uint8_t  phyIdentifier;  // can set CSMI_SAS_USE_PORT_IDENTIFIER
    uint8_t  portIdentifier; // can set CSMI_SAS_IGNORE_PORT
    uint8_t  connectionRate; // strongly recommend leaving as negotiated
    uint8_t  destinationSASAddress[8];
    uint32_t flags; // read, write, unspecified, must also specify pio, dma, etc for the protocol of the command being
                    // issued.
    uint32_t commandFISLen;
    M_SIZED_BY(commandFISLen) void* commandFIS; // pointer to a 20 byte array for a H2D fis.

    uint32_t dataLength; // length of data to read or write
    M_SIZED_BY_OR_NULL(dataLength)
    uint8_t* ptrData; // pointer to buffer to use as source for writes. This will be used for reads as well.

    uint32_t timeoutSeconds;
} csmiSTPIn, *ptrCsmiSTPIn;

typedef struct s_csmiSTPOut
{
    seatimer_t* stpTimer; // may be null, but incredibly useful for knowing how long a command took
    uint32_t    statusFISLen;
    M_SIZED_BY(statusFISLen)
    uint8_t* statusFIS; // Should not be null. In case of a drive error, this gives you what happened. This should point
                        // to a 20 byte array to store the result. May be D2H or PIO Setup depend on the command issued.
    uint32_t scrLen;    // uint32's not bytes.
    M_COUNTED_BY_OR_NULL(scrLen)
    uint32_t* scrPtr; // Optional. This is the current status and control registers value. See SATA spec for more
                      // details on the registers that these map to. These are not writable through this interface.
    uint8_t connectionStatus;
    bool    retryAsSSPPassthrough; // This may be set, but will only be set, if the driver does not support STP
                                   // passthrough, but DOES support taking a SCSI translatable CDB. This cannot tell
    // whether to use SAT or legacy CSMI passthrough though...that's a trial and error thing
    // unless we figure out which drivers and versions require that. -TJE
} csmiSTPOut, *ptrCsmiSTPOut;

static eReturnValues csmi_STP_Passthrough(CSMI_HANDLE               deviceHandle,
                                          uint32_t                  controllerNumber,
                                          ptrCsmiSTPIn              stpInputs,
                                          ptrCsmiSTPOut             stpOutputs,
                                          const tDevice* M_NULLABLE device)
{
    eReturnValues                 ret = SUCCESS;
    csmiIOin                      ioIn;
    csmiIOout                     ioOut;
    PCSMI_SAS_STP_PASSTHRU_BUFFER stpPassthrough             = M_NULLPTR;
    uint32_t                      stpPassthroughBufferLength = UINT32_C(0);
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));

    if (!stpInputs || !stpOutputs || !stpInputs->commandFIS ||
        !stpOutputs->statusFIS) // NOTE: other validation is done below.
    {
        return BAD_PARAMETER;
    }
    stpPassthroughBufferLength = sizeof(CSMI_SAS_STP_PASSTHRU_BUFFER) + stpInputs->dataLength;
    stpPassthrough             = C_CAST(PCSMI_SAS_STP_PASSTHRU_BUFFER,
                                        safe_calloc_aligned(stpPassthroughBufferLength, sizeof(uint8_t), sizeof(void*)));
    if (!stpPassthrough)
    {
        return MEMORY_FAILURE;
    }

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = stpPassthrough;
    ioIn.ioctlBufferSize  = stpPassthroughBufferLength;
    ioIn.dataLength       = C_CAST(uint32_t, stpPassthroughBufferLength - sizeof(IOCTL_HEADER));
    ioIn.ioctlCode        = CC_CSMI_SAS_STP_PASSTHRU;
    // ioIn.ioctlDirection = CSMI_SAS_DATA_READ;//This is set below, however it may only need to be set one way....will
    // only knwo when testing on linux since this is used there.
    ioIn.timeoutInSeconds = stpInputs->timeoutSeconds;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_SAS_SIGNATURE, safe_strlen(CSMI_SAS_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;
    ioOut.ioctlTimer   = stpOutputs->stpTimer;

    // setup stp specific parameters
    // command FIS

    stpPassthrough->Parameters.bConnectionRate = stpInputs->connectionRate;
    M_IGNORE_SAFE_ERRNO_CALL(
        safe_memcpy(stpPassthrough->Parameters.bDestinationSASAddress, 8, stpInputs->destinationSASAddress, 8),
        "SAS addresses are always 8 bytes and both destination and source are the same size");
    stpPassthrough->Parameters.bPhyIdentifier  = stpInputs->phyIdentifier;
    stpPassthrough->Parameters.bPortIdentifier = stpInputs->portIdentifier;
    stpPassthrough->Parameters.uDataLength     = stpInputs->dataLength;
    stpPassthrough->Parameters.uFlags          = stpInputs->flags;
    if (0 != safe_memcpy(stpPassthrough->Parameters.bCommandFIS, 20, stpInputs->commandFIS, H2D_FIS_LENGTH))
    {
        safe_free_aligned_core(C_CAST(void**, &stpPassthrough));
        return MEMORY_FAILURE;
    }

    if (stpPassthrough->Parameters.uFlags & CSMI_SAS_STP_WRITE)
    {
        ioIn.ioctlDirection = CSMI_SAS_DATA_WRITE;
        if (stpInputs->ptrData)
        {
            if (0 != safe_memcpy(stpPassthrough->bDataBuffer, stpInputs->dataLength, stpInputs->ptrData,
                                 stpInputs->dataLength))
            {
                safe_free_aligned_core(C_CAST(void**, &stpPassthrough));
                return MEMORY_FAILURE;
            }
        }
        else
        {
            safe_free_aligned_core(C_CAST(void**, &stpPassthrough));
            return BAD_PARAMETER;
        }
    }
    else
    {
        ioIn.ioctlDirection = CSMI_SAS_DATA_READ;
    }

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI STP Passthrough");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        // The command is still pending, so intentionally do not free stpPassthrough; the kernel may still
        // reference it. -TJE
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(stpPassthrough->IoctlHeader.ReturnCode);
        if (stpPassthrough->IoctlHeader.ReturnCode == CSMI_SAS_SCSI_EMULATION)
        {
            // this is a special case to say "retry with SSP and a CDB".
            stpOutputs->retryAsSSPPassthrough = true;
        }
        // if (sspPassthrough->IoctlHeader.ReturnCode == CSMI_SAS_STATUS_SUCCESS)

        if (stpPassthrough->Parameters.uFlags & CSMI_SAS_STP_READ)
        {
            // clear read data ptr first
            explicit_zeroes(stpInputs->ptrData, stpInputs->dataLength);
            if (stpPassthrough->Status.uDataBytes)
            {
                // copy what we got
                if (0 != safe_memcpy(stpInputs->ptrData, stpInputs->dataLength, stpPassthrough->bDataBuffer,
                                     M_Min(stpInputs->dataLength, stpPassthrough->Status.uDataBytes)))
                {
                    safe_free_aligned_core(C_CAST(void**, &stpPassthrough));
                    return MEMORY_FAILURE;
                }
            }
        }

        // copy back result
        if (0 != safe_memcpy(stpOutputs->statusFIS, stpOutputs->statusFISLen, stpPassthrough->Status.bStatusFIS,
                             D2H_FIS_LENGTH))
        {
            safe_free_aligned_core(C_CAST(void**, &stpPassthrough));
            return MEMORY_FAILURE;
        }

        if (stpOutputs->scrPtr)
        {
            // if the caller allocated memory for the SCR data, then copy it back for them
            if (0 != safe_memcpy(stpOutputs->scrPtr, stpOutputs->scrLen * sizeof(uint32_t), stpPassthrough->Status.uSCR,
                                 16 * sizeof(uint32_t)))
            {
                safe_free_aligned_core(C_CAST(void**, &stpPassthrough));
                return MEMORY_FAILURE;
            }
        }
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI STP Passthrough\n", ret);

    safe_free_aligned_core(C_CAST(void**, &stpPassthrough));

    return ret;
}

static void print_CSMI_SATA_Signature(const tDevice* M_NULLABLE device, PCSMI_SAS_SATA_SIGNATURE signature)
{
    if (signature)
    {
        print_str("\n====CSMI SATA Signature====\n");
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tPhy Identifier: %" CPRIu8 "\n",
                                               signature->bPhyIdentifier);
        print_str("\tSignature FIS:\n");
        print_tDevice_Verbose_FIS(device, VERBOSITY_COMMAND_VERBOSE, signature->bSignatureFIS, 20);
        print_str("\n");
    }
}

// TODO: consider using a pointer to a FIS to fill in on completion instead...
OPENSEA_TRANSPORT_API eReturnValues
csmi_Get_SATA_Signature(CSMI_HANDLE                               deviceHandle,
                        uint32_t                                  controllerNumber,
                        PCSMI_SAS_SATA_SIGNATURE_BUFFER M_NONNULL sataSignatureBuffer,
                        uint8_t                                   phyIdentifier,
                        const tDevice* M_NULLABLE                 device)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    M_INITIALIZE_STRUCTURE(sataSignatureBuffer, sizeof(CSMI_SAS_SATA_SIGNATURE_BUFFER));

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = sataSignatureBuffer;
    ioIn.ioctlBufferSize  = sizeof(CSMI_SAS_SATA_SIGNATURE_BUFFER);
    ioIn.dataLength       = sizeof(CSMI_SAS_SATA_SIGNATURE_BUFFER) - sizeof(IOCTL_HEADER);
    ioIn.ioctlCode        = CC_CSMI_SAS_GET_SATA_SIGNATURE;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_READ;
    ioIn.timeoutInSeconds = CSMI_SAS_TIMEOUT;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_SAS_SIGNATURE, safe_strlen(CSMI_SAS_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    sataSignatureBuffer->Signature.bPhyIdentifier = phyIdentifier;

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Get SATA Signature");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(sataSignatureBuffer->IoctlHeader.ReturnCode);
        print_CSMI_SATA_Signature(device, &sataSignatureBuffer->Signature);
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Get SATA Signature\n", ret);

    return ret;
}

static void print_CSMI_Get_SCSI_Address(const tDevice* M_NULLABLE device, PCSMI_SAS_GET_SCSI_ADDRESS_BUFFER scsiAddress)
{
    if (scsiAddress)
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n====CSMI Get SCSI Address====\n");
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                               "\tProvided SAS Address: %02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8
                                               "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "h\n",
                                               scsiAddress->bSASAddress[0], scsiAddress->bSASAddress[1],
                                               scsiAddress->bSASAddress[2], scsiAddress->bSASAddress[3],
                                               scsiAddress->bSASAddress[4], scsiAddress->bSASAddress[5],
                                               scsiAddress->bSASAddress[6], scsiAddress->bSASAddress[7]);
        print_tDevice_Verbose_Formatted_String(
            device, VERBOSITY_COMMAND_VERBOSE,
            "\tProvided SAS Lun: %02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8
            "%02" CPRIX8 "%02" CPRIX8 "h\n",
            scsiAddress->bSASLun[0], scsiAddress->bSASLun[1], scsiAddress->bSASLun[2], scsiAddress->bSASLun[3],
            scsiAddress->bSASLun[4], scsiAddress->bSASLun[5], scsiAddress->bSASLun[6], scsiAddress->bSASLun[7]);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tHost Index: %" CPRIu8 "\n",
                                               scsiAddress->bHostIndex);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tPath ID: %" CPRIu8 "\n",
                                               scsiAddress->bPathId);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tTarget ID: %" CPRIu8 "\n",
                                               scsiAddress->bTargetId);
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tLUN: %" CPRIu8 "\n",
                                               scsiAddress->bLun);
    }
}

OPENSEA_TRANSPORT_API eReturnValues csmi_Get_SCSI_Address(CSMI_HANDLE                                 deviceHandle,
                                                          uint32_t                                    controllerNumber,
                                                          PCSMI_SAS_GET_SCSI_ADDRESS_BUFFER M_NONNULL scsiAddressBuffer,
                                                          uint8_t                                     sasAddress[8],
                                                          uint8_t                                     lun[8],
                                                          const tDevice* M_NULLABLE                   device)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    M_INITIALIZE_STRUCTURE(scsiAddressBuffer, sizeof(CSMI_SAS_GET_SCSI_ADDRESS_BUFFER));

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = scsiAddressBuffer;
    ioIn.ioctlBufferSize  = sizeof(CSMI_SAS_GET_SCSI_ADDRESS_BUFFER);
    ioIn.dataLength       = sizeof(CSMI_SAS_GET_SCSI_ADDRESS_BUFFER) - sizeof(IOCTL_HEADER);
    ioIn.ioctlCode        = CC_CSMI_SAS_GET_SCSI_ADDRESS;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_READ;
    ioIn.timeoutInSeconds = CSMI_SAS_TIMEOUT;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_SAS_SIGNATURE, safe_strlen(CSMI_SAS_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(scsiAddressBuffer->bSASAddress, 8, sasAddress, 8),
                             "The SAS Address is always 8 bytes so this never fails");
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(scsiAddressBuffer->bSASLun, 8, lun, 8),
                             "The SAS Address is always 8 bytes so this never fails");

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Get SCSI Address");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(scsiAddressBuffer->IoctlHeader.ReturnCode);
        print_CSMI_Get_SCSI_Address(device, scsiAddressBuffer);
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Get SCSI Address\n", ret);

    return ret;
}

static void print_CSMI_Device_Address(PCSMI_SAS_GET_DEVICE_ADDRESS_BUFFER address)
{
    if (address)
    {
        print_str("\n====CSMI Get Device Address====\n");
        printf("\tProvided Host Index: %" CPRIu8 "\n", address->bHostIndex);
        printf("\tProvided Path ID: %" CPRIu8 "\n", address->bPathId);
        printf("\tProvided Target ID: %" CPRIu8 "\n", address->bTargetId);
        printf("\tProvided LUN: %" CPRIu8 "\n", address->bLun);
        printf("\tSAS Address: %02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8
               "%02" CPRIX8 "h\n",
               address->bSASAddress[0], address->bSASAddress[1], address->bSASAddress[2], address->bSASAddress[3],
               address->bSASAddress[4], address->bSASAddress[5], address->bSASAddress[6], address->bSASAddress[7]);
        printf("\tSAS Lun: %02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8
               "%02" CPRIX8 "h\n",
               address->bSASLun[0], address->bSASLun[1], address->bSASLun[2], address->bSASLun[3], address->bSASLun[4],
               address->bSASLun[5], address->bSASLun[6], address->bSASLun[7]);
    }
}

OPENSEA_TRANSPORT_API eReturnValues
csmi_Get_Device_Address(CSMI_HANDLE                                   deviceHandle,
                        uint32_t                                      controllerNumber,
                        PCSMI_SAS_GET_DEVICE_ADDRESS_BUFFER M_NONNULL deviceAddressBuffer,
                        uint8_t                                       hostIndex,
                        uint8_t                                       path,
                        uint8_t                                       target,
                        uint8_t                                       lun,
                        const tDevice* M_NULLABLE                     device)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    M_INITIALIZE_STRUCTURE(deviceAddressBuffer, sizeof(CSMI_SAS_GET_DEVICE_ADDRESS_BUFFER));

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = deviceAddressBuffer;
    ioIn.ioctlBufferSize  = sizeof(CSMI_SAS_GET_DEVICE_ADDRESS_BUFFER);
    ioIn.dataLength       = sizeof(CSMI_SAS_GET_DEVICE_ADDRESS_BUFFER) - sizeof(IOCTL_HEADER);
    ioIn.ioctlCode        = CC_CSMI_SAS_GET_DEVICE_ADDRESS;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_READ;
    ioIn.timeoutInSeconds = CSMI_SAS_TIMEOUT;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_SAS_SIGNATURE, safe_strlen(CSMI_SAS_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    deviceAddressBuffer->bHostIndex = hostIndex;
    deviceAddressBuffer->bPathId    = path;
    deviceAddressBuffer->bTargetId  = target;
    deviceAddressBuffer->bLun       = lun;

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Get Device Address\n");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        return TIMEOUT;
    }
    // validate result
    if (ret == SUCCESS && ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(deviceAddressBuffer->IoctlHeader.ReturnCode);
        print_CSMI_Device_Address(deviceAddressBuffer);
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Get Device Address\n", ret);

    return ret;
}

// TODO: SAS Task management function (can be used for a few things, but hard reset is most interesting
// CC_CSMI_SAS_TASK_MANAGEMENT

static void print_CSMI_Connector_Info(const tDevice* M_NULLABLE device, PCSMI_SAS_CONNECTOR_INFO_BUFFER connectorInfo)
{
    if (connectorInfo)
    {
        // need to loop through, but only print out non-zero structures since this data doesn't give us a count.
        // It is intended to be used alongside the phy info data which does provide a count, but we don't want to be
        // passing that count in for this right now.
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n====CSMI Connector Info====\n");
        for (uint8_t iter = UINT8_C(0); iter < 32; ++iter)
        {
            if (is_Empty(&connectorInfo->Reference[iter], 36))
            {
                break;
            }
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                   "\t----Connector %" CPRIu8 "----\n", iter);
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tConnector: %s\n",
                                                   connectorInfo->Reference[iter].bConnector);
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tPinout: \n");
            if (connectorInfo->Reference[iter].uPinout == 0)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tNot Reported\n");
            }
            else
            {
                if (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_UNKNOWN)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tUnknown\n");
                }
                if (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_SFF_8482)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tSFF-8482\n");
                }
                if (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_SFF_8470_LANE_1)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tSFF-8470 - Lane 1\n");
                }
                if (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_SFF_8470_LANE_2)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tSFF-8470 - Lane 2\n");
                }
                if (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_SFF_8470_LANE_3)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tSFF-8470 - Lane 3\n");
                }
                if (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_SFF_8470_LANE_4)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tSFF-8470 - Lane 4\n");
                }
                if (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_SFF_8484_LANE_1)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tSFF-8484 - Lane 1\n");
                }
                if (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_SFF_8484_LANE_2)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tSFF-8484 - Lane 2\n");
                }
                if (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_SFF_8484_LANE_3)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tSFF-8484 - Lane 3\n");
                }
                if (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_SFF_8484_LANE_4)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tSFF-8484 - Lane 4\n");
                }
                if ((connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_RESERVED_1) ||
                    (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_RESERVED_2) ||
                    (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_RESERVED_3) ||
                    (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_RESERVED_4) ||
                    (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_RESERVED_5) ||
                    (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_RESERVED_6) ||
                    (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_RESERVED_7) ||
                    (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_RESERVED_8) ||
                    (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_RESERVED_9) ||
                    (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_RESERVED_A) ||
                    (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_RESERVED_B) ||
                    (connectorInfo->Reference[iter].uPinout & CSMI_SAS_CON_RESERVED_C))
                {
                    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                           "\t\t\tReserved - %08" CPRIX32 "\n",
                                                           connectorInfo->Reference[iter].uPinout);
                }
            }
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tLocation: \n");
            if (connectorInfo->Reference[iter].bLocation == 0)
            {
            }
            else
            {
                if (connectorInfo->Reference[iter].bLocation & CSMI_SAS_CON_UNKNOWN)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tUnknown\n");
                }
                if (connectorInfo->Reference[iter].bLocation & CSMI_SAS_CON_INTERNAL)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tInternal\n");
                }
                if (connectorInfo->Reference[iter].bLocation & CSMI_SAS_CON_EXTERNAL)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tExternal\n");
                }
                if (connectorInfo->Reference[iter].bLocation & CSMI_SAS_CON_SWITCHABLE)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tSwitchable\n");
                }
                if (connectorInfo->Reference[iter].bLocation & CSMI_SAS_CON_AUTO)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tAuto\n");
                }
                if (connectorInfo->Reference[iter].bLocation & CSMI_SAS_CON_NOT_PRESENT)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tNot Present\n");
                }
                if (connectorInfo->Reference[iter].bLocation & CSMI_SAS_CON_RESERVED)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tReserved\n");
                }
                if (connectorInfo->Reference[iter].bLocation & CSMI_SAS_CON_NOT_CONNECTED)
                {
                    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\t\tNot Connected\n");
                }
            }
        }
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n");
    }
}

OPENSEA_TRANSPORT_API eReturnValues
csmi_Get_Connector_Info(CSMI_HANDLE                               deviceHandle,
                        uint32_t                                  controllerNumber,
                        PCSMI_SAS_CONNECTOR_INFO_BUFFER M_NONNULL connectorInfoBuffer,
                        const tDevice* M_NULLABLE                 device)
{
    eReturnValues ret = SUCCESS;
    csmiIOin      ioIn;
    csmiIOout     ioOut;
    M_INITIALIZE_STRUCTURE(&ioIn, sizeof(csmiIOin));
    M_INITIALIZE_STRUCTURE(&ioOut, sizeof(csmiIOout));
    M_INITIALIZE_STRUCTURE(connectorInfoBuffer, sizeof(CSMI_SAS_CONNECTOR_INFO_BUFFER));

    // setup inputs
    ioIn.controllerNumber = controllerNumber;
    ioIn.deviceHandle     = deviceHandle;
    ioIn.ioctlBuffer      = connectorInfoBuffer;
    ioIn.ioctlBufferSize  = sizeof(CSMI_SAS_CONNECTOR_INFO_BUFFER);
    ioIn.dataLength       = sizeof(CSMI_SAS_CONNECTOR_INFO_BUFFER) - sizeof(IOCTL_HEADER);
    ioIn.ioctlCode        = CC_CSMI_SAS_GET_CONNECTOR_INFO;
    ioIn.ioctlDirection   = CSMI_SAS_DATA_READ;
    ioIn.timeoutInSeconds = CSMI_SAS_TIMEOUT;
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(ioIn.ioctlSignature, 8, CSMI_SAS_SIGNATURE, safe_strlen(CSMI_SAS_SIGNATURE)),
                             "All signatures are defined by CSMI to fit within Windows's 8 byte signature "
                             "requirements. This should always pass!");
    ioIn.csmiVerbosity = get_Device_Verbosity(device);
    ioIn.device        = device;

    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending CSMI Get Connector Info");
    // issue command
    ret = issue_CSMI_IO(&ioIn, &ioOut);
    if (ret == TIMEOUT)
    {
        return TIMEOUT;
    }
    // validate result
    if (ioOut.sysIoctlReturn == CSMI_SYSTEM_IOCTL_SUCCESS)
    {
        ret = csmi_Return_To_OpenSea_Result(connectorInfoBuffer->IoctlHeader.ReturnCode);
        print_CSMI_Connector_Info(device, connectorInfoBuffer);
    }
    else
    {
        ret = OS_PASSTHROUGH_FAILURE;
    }

    print_tDevice_Return_Enum(device, "CSMI Get Connector Info\n", ret);

    return ret;
}

static eReturnValues csmi_Get_Basic_Info(CSMI_HANDLE                   deviceHandle,
                                         uint32_t                      controllerNumber,
                                         PCSMI_SAS_DRIVER_INFO_BUFFER  driverInfo,
                                         PCSMI_SAS_CNTLR_CONFIG_BUFFER controllerConfig,
                                         PCSMI_SAS_CNTLR_STATUS_BUFFER controllerStatus,
                                         const tDevice* M_NULLABLE     device)
{
    eReturnValues ret = SUCCESS;
    if (deviceHandle != CSMI_INVALID_HANDLE && driverInfo && controllerConfig)
    {
        if (SUCCESS != csmi_Get_Driver_Info(deviceHandle, controllerNumber, driverInfo, device))
        {
            ret = FAILURE;
        }
        if (SUCCESS != csmi_Get_Controller_Configuration(deviceHandle, controllerNumber, controllerConfig, device))
        {
            ret = FAILURE;
        }
        if (SUCCESS != csmi_Get_Controller_Status(deviceHandle, controllerNumber, controllerStatus, device))
        {
            ret = FAILURE;
        }
    }
    else
    {
        ret = BAD_PARAMETER;
    }
    return ret;
}

// Function to check for CSMI IO support on non-RAID devices (from Windows mostly since this can get around Win
// passthrough restrictions in some cases)
// TODO: need a way to make sure we are only checking this on drives not configured as a raid member.
bool handle_Supports_CSMI_IO(CSMI_HANDLE deviceHandle, const tDevice* M_NULLABLE device)
{
    bool csmiSupported = false;
    if (deviceHandle != CSMI_INVALID_HANDLE)
    {
        // Send the following 2 IOs to check if CSMI passthrough is supported on a device that is NOT a RAID device,
        // meaning it is not configured as a member of a RAID. eReturnValues csmi_Get_Driver_Info(CSMI_HANDLE
        // deviceHandle, uint32_t controllerNumber, PCSMI_SAS_DRIVER_INFO_BUFFER driverInfoBuffer, eVerbosityLevels
        // verbosity) eReturnValues csmi_Get_Controller_Configuration(CSMI_HANDLE deviceHandle, uint32_t
        // controllerNumber, PCSMI_SAS_CNTLR_CONFIG_BUFFER M_NONNULL ctrlConfigBuffer, eVerbosityLevels verbosity)
        CSMI_SAS_DRIVER_INFO_BUFFER  driverInfo;
        CSMI_SAS_CNTLR_CONFIG_BUFFER controllerConfig;
        CSMI_SAS_CNTLR_STATUS_BUFFER controllerStatus;
        M_INITIALIZE_STRUCTURE(&driverInfo, sizeof(CSMI_SAS_DRIVER_INFO_BUFFER));
        M_INITIALIZE_STRUCTURE(&controllerConfig, sizeof(CSMI_SAS_CNTLR_CONFIG_BUFFER));
        M_INITIALIZE_STRUCTURE(&controllerStatus, sizeof(CSMI_SAS_CNTLR_STATUS_BUFFER));
        if (SUCCESS == csmi_Get_Basic_Info(deviceHandle, 0, &driverInfo, &controllerConfig, &controllerStatus, device))
        {
            csmiSupported = true;
        }
    }
    return csmiSupported;
}

#    if defined(_WIN32)
OPENSEA_TRANSPORT_API bool device_Supports_CSMI_With_RST(const tDevice* M_NONNULL device)
{
    bool csmiWithRSTSupported = false;
    if (handle_Supports_CSMI_IO(device->os_info.scsiSRBHandle, device))
    {
        // check for FWDL IOCTL support. If this works, then the Intel Additions are supported.
#        if defined(ENABLE_INTEL_RST)
        if (supports_Intel_Firmware_Download(device))
        {
            csmiWithRSTSupported = true;
        }
#        endif // ENABLE_INTEL_RST
    }
    return csmiWithRSTSupported;
}
#    endif //_WIN32
// This is really only here for Windows, but could be used under Linux if you wanted to use CSMI instead of SGIO, but
// that really is unnecessary controller number is to target the CSMI IOCTL inputs on non-windows. hostController is a
// SCSI address number, which may or may not be different...If these end up the same on Linux, this should be update to
// remove the duplicate parameters. If not, delete part of this comment. NOTE: this does not handle Intel NVMe devices
// in JBOD mode right now. These devices will be handled separately from this function which focuses on SATA/SAS
M_PARAM_RW(2)
OPENSEA_TRANSPORT_API eReturnValues jbod_Setup_CSMI_Info(M_ATTR_UNUSED CSMI_HANDLE deviceHandle,
                                                         tDevice* M_NONNULL        device,
                                                         uint8_t                   controllerNumber,
                                                         uint8_t                   hostController,
                                                         uint8_t                   pathidBus,
                                                         uint8_t                   targetID,
                                                         uint8_t                   lun)
{
    eReturnValues ret = SUCCESS;
    M_USE_UNUSED(deviceHandle);
    device->os_info.csmiDeviceData = M_REINTERPRET_CAST(ptrCsmiDeviceInfo, safe_calloc(1, sizeof(csmiDeviceInfo)));
    if (device->os_info.csmiDeviceData)
    {
#    if defined(_WIN32)
        device->os_info.csmiDeviceData->csmiDevHandle = device->os_info.scsiSRBHandle;
#    else  //_WIN32
        device->os_info.csmiDeviceData->csmiDevHandle = device->os_info.fd;
#    endif //_WIN32
        device->os_info.csmiDeviceData->controllerNumber    = controllerNumber;
        device->os_info.csmiDeviceData->csmiDeviceInfoValid = true;
        // Read controller info, driver info, get phy info for this device too...in non-RAID mode, Windows scsi address
        // should match the csmi scsi address
        CSMI_SAS_DRIVER_INFO_BUFFER  driverInfo;
        CSMI_SAS_CNTLR_CONFIG_BUFFER controllerConfig;
        CSMI_SAS_CNTLR_STATUS_BUFFER controllerStatus;
        M_INITIALIZE_STRUCTURE(&driverInfo, sizeof(CSMI_SAS_DRIVER_INFO_BUFFER));
        M_INITIALIZE_STRUCTURE(&controllerConfig, sizeof(CSMI_SAS_CNTLR_CONFIG_BUFFER));
        M_INITIALIZE_STRUCTURE(&controllerStatus, sizeof(CSMI_SAS_CNTLR_STATUS_BUFFER));
#    if defined(CSMI_DEBUG)
        print_str("JSCI: Getting driver Info, controller config, and controller status\n");
#    endif // CSMI_DEBUG
        if (SUCCESS == csmi_Get_Basic_Info(device->os_info.csmiDeviceData->csmiDevHandle, 0, &driverInfo,
                                           &controllerConfig, &controllerStatus, device))
        {
            bool gotSASAddress                               = false;
            device->os_info.csmiDeviceData->csmiMajorVersion = driverInfo.Information.usCSMIMajorRevision;
            device->os_info.csmiDeviceData->csmiMinorVersion = driverInfo.Information.usCSMIMinorRevision;
            device->os_info.csmiDeviceData->controllerFlags  = controllerConfig.Configuration.uControllerFlags;
            device->os_info.csmiDeviceData->lun              = lun;
            // set CSMI scsi address based on what was passed in since it may be needed later
            device->os_info.csmiDeviceData->scsiAddress.hostIndex = hostController;
            device->os_info.csmiDeviceData->scsiAddress.pathId    = pathidBus;
            device->os_info.csmiDeviceData->scsiAddress.targetId  = targetID;
            device->os_info.csmiDeviceData->scsiAddress.lun       = lun;
            device->os_info.csmiDeviceData->scsiAddressValid      = true;

            // before continuing, check if this is a known driver to work around known issues.
            device->os_info.csmiDeviceData->csmiKnownDriverType = get_Known_CSMI_Driver_Type(&driverInfo.Information);

            // get SAS Address
#    if defined(CSMI_DEBUG)
            print_str("JSCI: Getting SAS Address\n");
#    endif // CSMI_DEBUG
            CSMI_SAS_GET_DEVICE_ADDRESS_BUFFER addressBuffer;
            // skip this on HPCISS as it causes a hang for some unknown reason.
            if (device->os_info.csmiDeviceData->csmiKnownDriverType != CSMI_DRIVER_HPCISS &&
                SUCCESS == csmi_Get_Device_Address(device->os_info.csmiDeviceData->csmiDevHandle,
                                                   device->os_info.csmiDeviceData->controllerNumber, &addressBuffer,
                                                   hostController, pathidBus, targetID, lun, device))
            {
                M_IGNORE_SAFE_ERRNO_CALL(
                    safe_memcpy(device->os_info.csmiDeviceData->sasAddress, 8, addressBuffer.bSASAddress, 8),
                    "The SAS Address is always 8 bytes so this never fails");
                M_IGNORE_SAFE_ERRNO_CALL(
                    safe_memcpy(device->os_info.csmiDeviceData->sasLUN, 8, addressBuffer.bSASLun, 8),
                    "The SAS Address is always 8 bytes so this never fails");
                gotSASAddress = true;
#    if defined(CSMI_DEBUG)
                print_str("JSCI: Successfully got SAS address\n");
#    endif // CSMI_DEBUG
            }
            else
            {
                // Need to figure out the device another way to get the SAS address IF this is a SAS drive. If this is
                // SATA, this is less important overall unless it's on a SAS HBA, but a driver should be able to handle
                // this call already. The only other place to find a SAS Address is in the RAID Config, but the drive
                // may or may not be listed there...try it anyways...if we still don't find it, we'll only get the
                // sasAddress from the phy info. RAID info/config will only be available if it's a SAS or SATA RAID
                // capable controller
#    if defined(CSMI_DEBUG)
                print_str("JSCI: Using alternate method to get SAS address. Checking for compatible controller flags "
                          "first.\n");
#    endif // CSMI_DEBUG
                if (controllerConfig.Configuration.uControllerFlags & CSMI_SAS_CNTLR_SAS_RAID ||
                    controllerConfig.Configuration.uControllerFlags & CSMI_SAS_CNTLR_SATA_RAID ||
                    controllerConfig.Configuration.uControllerFlags & CSMI_SAS_CNTLR_SMART_ARRAY)
                {
                    CSMI_SAS_RAID_INFO_BUFFER raidInfo;
#    if defined(CSMI_DEBUG)
                    print_str("JSCI: Getting RAID info\n");
#    endif // CSMI_DEBUG
                    if (SUCCESS ==
                        csmi_Get_RAID_Info(device->os_info.csmiDeviceData->csmiDevHandle, 0, &raidInfo, device))
                    {
#    if defined(CSMI_DEBUG)
                        printf("JSCI: Checking RAID sets. Number of RAID sets: %" CPRIu32 "\n",
                               raidInfo.Information.uNumRaidSets);
#    endif // CSMI_DEBUG
                        for (uint32_t raidSet = UINT32_C(0);
                             !gotSASAddress && raidSet < raidInfo.Information.uNumRaidSets; ++raidSet)
                        {
                            // with the RAID info, now we can allocate and read the RAID config
                            uint32_t raidConfigLength = C_CAST(
                                uint32_t, sizeof(CSMI_SAS_RAID_CONFIG_BUFFER) +
                                              (raidInfo.Information.uMaxDrivesPerSet * sizeof(CSMI_SAS_RAID_DRIVES)));
                            PCSMI_SAS_RAID_CONFIG_BUFFER raidConfig = M_REINTERPRET_CAST(
                                PCSMI_SAS_RAID_CONFIG_BUFFER, safe_calloc(raidConfigLength, sizeof(uint8_t)));
                            if (raidConfig)
                            {
#    if defined(CSMI_DEBUG)
                                printf("JSCI: Getting RAID config for RAID set %" PRIu32 "\n", raidSet);
#    endif // CSMI_DEBUG
                                if (SUCCESS == csmi_Get_RAID_Config(device->os_info.csmiDeviceData->csmiDevHandle, 0,
                                                                    raidConfig, raidConfigLength, raidSet,
                                                                    CSMI_SAS_RAID_DATA_DRIVES, device))
                                {
#    if defined(CSMI_DEBUG)
                                    printf("JSCI: Checking drive count (%" CPRIu8 ")\n",
                                           raidConfig->Configuration.bDriveCount);
#    endif // CSMI_DEBUG
                                    if (raidConfig->Configuration.bDriveCount < CSMI_SAS_RAID_DRIVE_COUNT_TOO_BIG)
                                    {
                                        for (uint32_t driveIter = UINT32_C(0);
                                             !gotSASAddress && driveIter < raidInfo.Information.uMaxDrivesPerSet &&
                                             driveIter < raidConfig->Configuration.bDriveCount;
                                             ++driveIter)
                                        {
                                            bool driveInfoValid =
                                                true; // for version 81 and earlier, assume this is true.
#    if defined(CSMI_DEBUG)
                                            printf("JSCI: Checking CSMI Revision: %" CPRIu16 ".%" CPRIu16 "\n",
                                                   driverInfo.Information.usCSMIMajorRevision,
                                                   driverInfo.Information.usCSMIMinorRevision);
#    endif // CSMI_DEBUG
                                            if (driverInfo.Information.usCSMIMajorRevision > 0 ||
                                                driverInfo.Information.usCSMIMinorRevision > 81)
                                            {
#    if defined(CSMI_DEBUG)
                                                print_str("JSCI: CSMI Minor rev > 81, so checking bDataType\n");
#    endif // CSMI_DEBUG
                                                switch (raidConfig->Configuration.bDataType)
                                                {
                                                case CSMI_SAS_RAID_DATA_DRIVES:
                                                    break;
                                                case CSMI_SAS_RAID_DATA_DEVICE_ID:
                                                case CSMI_SAS_RAID_DATA_ADDITIONAL_DATA:
                                                default:
                                                    driveInfoValid = false;
                                                    break;
                                                }
                                            }
                                            if (driveInfoValid)
                                            {
#    if defined(CSMI_DEBUG)
                                                print_str("JSCI: Checking for matching device information\n");
#    endif // CSMI_DEBUG
                                                if (strstr(C_CAST(const char*,
                                                                  raidConfig->Configuration.Drives[driveIter].bModel),
                                                           device->drive_info.product_identification) &&
                                                    strstr(
                                                        C_CAST(
                                                            const char*,
                                                            raidConfig->Configuration.Drives[driveIter].bSerialNumber),
                                                        device->drive_info.serialNumber))
                                                {
                                                    // Found the match!!!
                                                    M_IGNORE_SAFE_ERRNO_CALL(
                                                        safe_memcpy(
                                                            device->os_info.csmiDeviceData->sasAddress, 8,
                                                            raidConfig->Configuration.Drives[driveIter].bSASAddress, 8),
                                                        "The SAS Address is always 8 bytes so this never fails");
                                                    M_IGNORE_SAFE_ERRNO_CALL(
                                                        safe_memcpy(device->os_info.csmiDeviceData->sasLUN, 8,
                                                                    raidConfig->Configuration.Drives[driveIter].bSASLun,
                                                                    8),
                                                        "The SAS Address is always 8 bytes so this never fails");
                                                    // Intel drivers are known to support a SASAddress that is all
                                                    // zeroes as a valid address, so trust this result for these drivers
                                                    // -TJE
                                                    if (is_Intel_Driver(
                                                            device->os_info.csmiDeviceData->csmiKnownDriverType) ||
                                                        !is_Empty(device->os_info.csmiDeviceData->sasAddress,
                                                                  8)) // an empty (all zeros) SAS address means it is
                                                                      // not valid, such as on a SATA controller. NOTE:
                                                                      // Some SATA controllers will fill this is, but
                                                                      // this is not guaranteed-TJE
                                                    {
#    if defined(CSMI_DEBUG)
                                                        print_str(
                                                            "JSCI: Found matching drive data. Can send CSMI IOs in "
                                                            "addition to normal system IOs\n");
#    endif // CSMI_DEBUG
                                                        gotSASAddress = true;
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                                safe_free_csmi_raid_config(&raidConfig);
                            }
                        }
                    }
                }
            }

            // Attempt to read phy info to get phy identifier and port identifier data...this may not work on RST NVMe
            // if this code is hit...that's OK since we are unlikely to see that. NOTE: AMD's rcraid driver seems to
            // treat non-raid drives slightly different in the phy info output. In the case I observed, the raid drives
            // were in the phy info, but the
            //       non-RAID drive was not shown here at all. However in the RAID IOCTLs, it does show as a separate
            //       single drive raid (but no MN or SN info to match to it). So it does not appear possible to issue a
            //       CSMI passthrough command to non-raid drives. This is completely opposite of what the Intel drivers
            //       do. Intel's drivers show every drive attached, RAID or non-RAID in the phy info. This may be
            //       something we want to detect in the future to reduce the number of IOCTLs sent, but for now, it
            //       works ok. We can optimize this more later. -TJE
            CSMI_SAS_PHY_INFO_BUFFER phyInfo;
            bool                     foundPhyInfo = false;
#    if defined(CSMI_DEBUG)
            print_str("JSCI: Getting Phy info\n");
#    endif // CSMI_DEBUG
            if (SUCCESS == csmi_Get_Phy_Info(device->os_info.csmiDeviceData->csmiDevHandle,
                                             device->os_info.csmiDeviceData->controllerNumber, &phyInfo, device))
            {
                // TODO: Is there a better way to match against the port identifier with the address information
                // provided? match to attached port or phy identifier???
#    if defined(CSMI_DEBUG)
                printf("JSCI: Checking Phy info for a match. Number of phys: %" CPRIu8 "\n",
                       phyInfo.Information.bNumberOfPhys);
#    endif // CSMI_DEBUG
                for (uint8_t phyIter = UINT8_C(0), physFound = UINT8_C(0);
                     !foundPhyInfo && physFound < phyInfo.Information.bNumberOfPhys && phyIter < UINT8_C(32); ++phyIter)
                {
                    if (phyInfo.Information.Phy[phyIter].Attached.bDeviceType != CSMI_SAS_NO_DEVICE_ATTACHED)
                    {
                        ++physFound;
#    if defined(CSMI_DEBUG)
                        print_str("JSCI: Checking SAS address match\n");
#    endif // CSMI_DEBUG
                        if (gotSASAddress && memcmp(phyInfo.Information.Phy[phyIter].Attached.bSASAddress,
                                                    device->os_info.csmiDeviceData->sasAddress, 8) == 0)
                        {
                            // Found it. We can save the portID and phyID to use to issue commands :)
                            device->os_info.csmiDeviceData->portIdentifier =
                                phyInfo.Information.Phy[phyIter].bPortIdentifier;
                            device->os_info.csmiDeviceData->phyIdentifier =
                                phyInfo.Information.Phy[phyIter].Attached.bPhyIdentifier;
                            device->os_info.csmiDeviceData->portProtocol =
                                phyInfo.Information.Phy[phyIter].Attached.bTargetPortProtocol;
                            foundPhyInfo = true;
#    if defined(CSMI_DEBUG)
                            print_str("JSCI: Found a matching SAS address!\n");
#    endif // CSMI_DEBUG
                        }
                        else if (!gotSASAddress)
                        {
#    if defined(CSMI_DEBUG)
                            print_str("JSCI: No SAS address to match. Attempting passthrough commands to match\n");
#    endif // CSMI_DEBUG
                            ScsiIoCtx csmiPTCmd;
                            M_INITIALIZE_STRUCTURE(&csmiPTCmd, sizeof(ScsiIoCtx));
                            csmiPTCmd.device        = device;
                            csmiPTCmd.timeout       = DEFAULT_COMMAND_TIMEOUT;
                            csmiPTCmd.direction     = XFER_DATA_IN;
                            csmiPTCmd.psense        = device->drive_info.lastCommandSenseData;
                            csmiPTCmd.senseDataSize = SPC3_SENSE_LEN;
                            // Don't have a SAS Address to match to, so we need to send an identify or inquiry to the
                            // device to see if it is the same MN, then check the SN. NOTE: This will not work if we
                            // don't already know the sasLUN for SAS drives. SATA will be ok though.
                            device->os_info.csmiDeviceData->portIdentifier =
                                phyInfo.Information.Phy[phyIter].bPortIdentifier;
                            device->os_info.csmiDeviceData->phyIdentifier =
                                phyInfo.Information.Phy[phyIter].Attached.bPhyIdentifier;
                            device->os_info.csmiDeviceData->portProtocol =
                                phyInfo.Information.Phy[phyIter].Attached.bTargetPortProtocol;
                            M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(&device->os_info.csmiDeviceData->sasAddress[0], 8,
                                                                 phyInfo.Information.Phy[phyIter].Attached.bSASAddress,
                                                                 8),
                                                     "The SAS Address is always 8 bytes so this never fails");
                            // Attempt passthrough command and compare identifying data.
                            // for this to work, SCSIIoCTX structure must be manually defined for what we want to do
                            // right now and call the CSMI IO directly...not great, but don't want to have other force
                            // flags elsewhere at the moment- TJE
                            if (phyInfo.Information.Phy[phyIter].Attached.bTargetPortProtocol &
                                    CSMI_SAS_PROTOCOL_SATA ||
                                phyInfo.Information.Phy[phyIter].Attached.bTargetPortProtocol & CSMI_SAS_PROTOCOL_STP)
                            {
                                // ATA identify
                                DECLARE_ZERO_INIT_ARRAY(uint8_t, identifyData, 512);
                                ataPassthroughCommand identify = create_ata_pio_in_cmd(
                                    device, ATA_IDENTIFY, ATA_CMD_TYPE_TASKFILE, 1, identifyData, 512);
                                csmiPTCmd.pdata       = identifyData;
                                csmiPTCmd.dataLength  = 512;
                                csmiPTCmd.pAtaCmdOpts = &identify;
#    if defined(CSMI_DEBUG)
                                print_str("JSCI: Detected SATA protocol. Attempting Identify CMD\n");
#    endif // CSMI_DEBUG
                                if (SUCCESS == send_CSMI_IO(&csmiPTCmd))
                                {
                                    // compare MN and SN...if match, then we have found the drive!
                                    DECLARE_ZERO_INIT_ARRAY(char, ataMN, ATA_IDENTIFY_MN_LENGTH + 1);
                                    DECLARE_ZERO_INIT_ARRAY(char, ataSN, ATA_IDENTIFY_SN_LENGTH + 1);
                                    DECLARE_ZERO_INIT_ARRAY(char, ataFW, ATA_IDENTIFY_FW_LENGTH + 1);
                                    fill_ATA_Strings_From_Identify_Data(identifyData, ataMN, ataSN, ataFW);

                                    // check for a match
#    if defined(CSMI_DEBUG)
                                    print_str("JSCI: Identify Successful\n");
#    endif // CSMI_DEBUG
                                    if (strcmp(ataMN, device->drive_info.product_identification) == 0 &&
                                        strcmp(ataSN, device->drive_info.serialNumber) == 0)
                                    {
                                        // found a match!
#    if defined(CSMI_DEBUG)
                                        print_str("JSCI: Found a matching MN/SN!\n");
#    endif // CSMI_DEBUG
                                        foundPhyInfo = true;
                                    }
                                }
                            }
                            else if (phyInfo.Information.Phy[phyIter].Attached.bTargetPortProtocol &
                                     CSMI_SAS_PROTOCOL_SSP)
                            {
                                // SCSI Inquiry and read unit serial number VPD page
                                DECLARE_ZERO_INIT_ARRAY(uint8_t, inqData, 96);
                                DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);
                                cdb[CDB_OPERATION_CODE] = INQUIRY_CMD;
                                /*if (evpd)
                                {
                                    cdb[CDB_1] |= BIT0;
                                }*/
                                cdb[CDB_2] = 0; // pageCode;
                                cdb[CDB_3] = M_Byte1(96);
                                cdb[CDB_4] = M_Byte0(96);
                                cdb[CDB_5] = 0; // control

                                csmiPTCmd.cdbLength = CDB_LEN_6;
                                M_IGNORE_SAFE_ERRNO_CALL(
                                    safe_memcpy(csmiPTCmd.cdb, SCSI_IO_CTX_MAX_CDB_LEN, cdb, 6),
                                    "This copy will always succeed due to CDB being much larger than 6 bytes");
                                csmiPTCmd.dataLength = 96;
                                csmiPTCmd.pdata      = inqData;
#    if defined(CSMI_DEBUG)
                                print_str("JSCI: Detected SSP protocol. Attempting Inquiry\n");
#    endif // CSMI_DEBUG
                                if (SUCCESS == send_CSMI_IO(&csmiPTCmd))
                                {
                                    // TODO: If this is a multi-LUN device, this won't currently work and it may not be
                                    // possible to make this work if we got to this case in the first place. HOPEFULLY
                                    // the other CSMI translation IOCTLs just work and this is unnecessary. - TJE If MN
                                    // matches, send inquiry to unit SN vpd page to confirm we have a matching SN
                                    DECLARE_ZERO_INIT_ARRAY(char, inqVendor, 9);
                                    DECLARE_ZERO_INIT_ARRAY(char, inqProductID, 17);
                                    // copy the strings
                                    M_IGNORE_SAFE_ERRNO_CALL(
                                        safe_memcpy(inqVendor, 9, &inqData[8], 8),
                                        "This copy will always succeed due to inqVendor being larger than 8 bytes");
                                    M_IGNORE_SAFE_ERRNO_CALL(
                                        safe_memcpy(inqProductID, 17, &inqData[16], 16),
                                        "This copy will always succeed due to inqProductID being larger than 16 bytes");
                                    // remove whitespace
                                    remove_Leading_And_Trailing_Whitespace_Len(inqVendor, 9);
                                    remove_Leading_And_Trailing_Whitespace_Len(inqProductID, 17);
                                    // compare to tDevice
#    if defined(CSMI_DEBUG)
                                    print_str("JSCI: Inquiry Successful\n");
#    endif // CSMI_DEBUG
                                    if (strcmp(inqVendor, device->drive_info.T10_vendor_ident) == 0 &&
                                        strcmp(inqProductID, device->drive_info.product_identification) == 0)
                                    {
#    if defined(CSMI_DEBUG)
                                        print_str("JSCI: MN/Vendor match. Checking SN\n");
#    endif // CSMI_DEBUG
           // now read the unit SN VPD page since this matches so far that way we can compare the serial number. Not
           // checking SCSI 2 since every SAS drive *SHOULD* support this.
                                        explicit_zeroes(inqData, 96);
                                        // change CDB to read unit SN page
                                        cdb[CDB_1] |= BIT0;
                                        cdb[CDB_2] = UNIT_SERIAL_NUMBER;
#    if defined(CSMI_DEBUG)
                                        print_str("JSCI: Requesting Unit SN page\n");
#    endif // CSMI_DEBUG
                                        if (SUCCESS == send_CSMI_IO(&csmiPTCmd))
                                        {
                                            // check the SN
                                            uint16_t serialNumberLength =
                                                M_Min(M_BytesTo2ByteValue(inqData[2], inqData[3]), 96) + 1;
                                            char* serialNumber = M_REINTERPRET_CAST(
                                                char*, safe_calloc(serialNumberLength, sizeof(char)));
                                            if (serialNumber)
                                            {
                                                M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(serialNumber, serialNumberLength,
                                                                                     &inqData[4],
                                                                                     serialNumberLength - 1),
                                                                         "Always copies 1 less than size, so always "
                                                                         "succeeds and leaves null terminated");
                                                if (strcmp(serialNumber, device->drive_info.serialNumber) == 0)
                                                {
#    if defined(CSMI_DEBUG)
                                                    print_str("JSCI: Found a matching SN!\n");
#    endif // CSMI_DEBUG
           // found a match!
                                                    foundPhyInfo = true;
                                                    // TODO: To help prevent multiport or multi-lun issues, we should
                                                    // REALLY check the device identification VPD page, but that can be
                                                    // a future enhancement
                                                }
                                                safe_free(&serialNumber);
                                            }
                                        }
                                        // else...catastrophic failure? Not sure what to do here since this should be
                                        // really rare to begin with.
                                    }
                                }
                            }
                        }
                    }
                    else
                    {
#    if defined(CSMI_DEBUG)
                        printf("JSCI: Skipping phy %" PRIu8 " as it is marked no device attached\n", phyIter);
#    endif // CSMI_DEBUG
                    }
                }
            }

            if (!foundPhyInfo)
            {
#    if defined(CSMI_DEBUG)
                print_str("JSCI: No phy info. Not enough information to use CSMI passthrough\n");
#    endif // CSMI_DEBUG
           // We don't have enough information to use CSMI passthrough on this device. Free memory and return
           // NOT_SUPPORTED
                safe_free_csmi_dev_info(&device->os_info.csmiDeviceData);
                ret = NOT_SUPPORTED;
            }

#    if defined(_WIN32) && defined(ENABLE_INTEL_RST)
            // Check if Intel Driver and if FWDL IOs are supported or not. version 14.8+
            if (strncmp(C_CAST(const char*, driverInfo.Information.szName), "iaStor", 6) == 0)
            {
#        if defined(CSMI_DEBUG)
                print_str("JSCI: Detected intel driver\n");
#        endif // CSMI_DEBUG
               // Intel driver, check for Additional IOCTLs by trying to read FWDL info
                if (supports_Intel_Firmware_Download(device))
                {
                    // No need to do anything here right now since the function above will fill in parameters as
                    // necessary.
#        if defined(CSMI_DEBUG)
                    print_str("JSCI: Intel driver supports unique FWDL IOCTLs\n");
#        endif // CSMI_DEBUG
                }
            }
#    endif //_WIN32 && ENABLE_INTEL_RST
        }
        else
        {
            ret = NOT_SUPPORTED;
        }
    }
    else
    {
        ret = MEMORY_FAILURE;
    }
#    if defined(CSMI_DEBUG)
    printf("JSCI: Returning %d\n", ret);
#    endif // CSMI_DEBUG
    return ret;
}

//-----------------------------------------------------------------------------
//
//  close_CSMI_RAID_Device()
//
//! \brief   Description:  Given a M_NONNULL device, close it's handle.
//
//  Entry:
//!   \param[in] device = device stuct that holds device information.
//!
//  Exit:
//!   \return SUCCESS - pass, !SUCCESS fail or something went wrong
//
//-----------------------------------------------------------------------------
M_PARAM_RW(1) OPENSEA_TRANSPORT_API eReturnValues close_CSMI_RAID_Device(tDevice* device)
{

    if (device != M_NULLPTR)
    {
#    if defined(_WIN32)
        if (CloseHandle(device->os_info.fd))
        {
            set_Device_Last_Error(device, 0);
        }
        else
        {
            set_Device_Last_Error(device, GetLastError());
        }
        safe_free_csmi_dev_info(&device->os_info.csmiDeviceData);
        device->os_info.fd = INVALID_HANDLE_VALUE;
#    else  //_WIN32
        if (close(device->os_info.fd))
        {
            set_Device_Last_Error(device, errno);
        }
        else
        {
            set_Device_Last_Error(device, 0);
        }
        device->os_info.fd = -1;
#    endif //_WIN32
        safe_free_csmi_dev_info(&device->os_info.csmiDeviceData);
        return SUCCESS;
    }
    else
    {
        return MEMORY_FAILURE;
    }
}

static bool get_CSMI_Handle_Fields_From_Input(const char* filename,
                                              bool*       isIntelFormat,
                                              uint32_t*   field1,
                                              uint32_t*   field2,
                                              uint32_t*   field3,
                                              uint32_t*   field4,
                                              char**      nixbasehandle)
{
    if (filename && isIntelFormat && field1 && field2 && field3 && field4)
    {
        char* end = M_NULLPTR;
        // need to update str pointer as we scan the string, but not actually modifying data
        const char* str = filename;
        if (strstr(filename, "csmi:") == str) // must begin with this
        {
            str += safe_strlen("csmi:");
            unsigned long value = 0UL;
            if (0 != safe_strtoul(&value, str, &end, BASE_10_DECIMAL))
            {
                return false;
            }
            else
            {
                *field1 = C_CAST(uint32_t, value);
                end += 1; // move past next :
                // now check if end ptr begins with N to detect if intel format or not
                if (end[0] == 'N' && end[1] == ':')
                {
                    *isIntelFormat = true;
                    end += 2; // move past : after N
                }
                else
                {
                    *isIntelFormat = false;
                }
                str = end;
                if (0 != safe_strtoul(&value, str, &end, BASE_10_DECIMAL))
                {
                    return false;
                }
                else
                {
                    *field2 = C_CAST(uint32_t, value);
                    end += 1; // move past next :
                    str = end;
                    if (0 != safe_strtoul(&value, str, &end, BASE_10_DECIMAL))
                    {
                        return false;
                    }
                    else
                    {
                        *field3 = C_CAST(uint32_t, value);
                        end += 1; // move past next :
                        str = end;
                        if (0 != safe_strtoul(&value, str, &end, BASE_10_DECIMAL))
                        {
                            return false;
                        }
                        else
                        {
                            *field4 = C_CAST(uint32_t, value);
                            if (strcmp(end, "") == 0)
                            {
                                return true;
                            }
                            else
                            {
                                // Linux can have a string at the end.
                                // If this parameter was provided, duplicate it to pass out
                                if (nixbasehandle)
                                {
                                    if (0 == safe_strdup(nixbasehandle, end))
                                    {
                                        return true;
                                    }
                                    else
                                    {
                                        return false;
                                    }
                                }
                                else
                                {
                                    return false;
                                }
                            }
                        }
                    }
                }
            }
        }
        else
        {
            return false;
        }
    }
    else
    {
        return false;
    }
}

// TODO: Accept SASAddress and SASLun inputs
M_PARAM_RO(1)
M_PARAM_RW(2)
OPENSEA_TRANSPORT_API eReturnValues get_CSMI_RAID_Device(const char* M_NONNULL filename, tDevice* M_NONNULL device)
{
    eReturnValues ret           = FAILURE;
    uint32_t      controllerNum = UINT32_C(0);
    uint32_t      portID        = UINT32_C(0);
    uint32_t      phyID         = UINT32_C(0);
    uint32_t      lun           = UINT32_C(0);
    // Need to open this handle and setup some information then fill in the device information.
    if (!(validate_Device_Struct(device->sanity)))
    {
#    if defined(CSMI_DEBUG)
        print_str("GRD: Failure validating device struct\n");
#    endif // CSMI_DEBUG
        return LIBRARY_MISMATCH;
    }
    // set the handle name first...since the tokenizing below will break it apart
    set_Device_Handle_Name(device, filename);
    bool      intelNVMe   = false;
    uint32_t *intelPathID = &portID, *intelTargetID = &phyID, *intelLun = &lun;
    char*     baseHandle = M_NULLPTR;
    if (!get_CSMI_Handle_Fields_From_Input(filename, &intelNVMe, &controllerNum, &portID, &phyID, &lun, &baseHandle))
    {
#    if defined(CSMI_DEBUG)
        print_str("GRD: Handle doesn't match std csmi format or Intel NVMe csmi format!\n");
#    endif // CSMI_DEBUG
        safe_free(&baseHandle);
        return BAD_PARAMETER;
    }
#    if defined(_WIN32)
    if (baseHandle && safe_strlen(baseHandle) > 0)
    {
        safe_free(&baseHandle);
        return BAD_PARAMETER;
    }
    else
    {
        DECLARE_ZERO_INIT_ARRAY(char, friendlyName, OS_HANDLE_FRIENDLY_NAME_MAX_LENGTH);
        int snprintfres = 0;
        if (intelNVMe)
        {
            snprintfres = snprintf_err_handle(friendlyName, OS_HANDLE_FRIENDLY_NAME_MAX_LENGTH,
                                              CSMI_HANDLE_BASE_NAME ":%" PRIu32 ":N:%" PRIu32 ":%" PRIu32 ":%" PRIu32,
                                              controllerNum, portID, phyID, lun);
        }
        else
        {
            snprintfres = snprintf_err_handle(friendlyName, OS_HANDLE_FRIENDLY_NAME_MAX_LENGTH,
                                              CSMI_HANDLE_BASE_NAME ":%" PRIu32 ":%" PRIu32 ":%" PRIu32 ":%" PRIu32,
                                              controllerNum, portID, phyID, lun);
        }
        if (snprintfres < 1 || snprintfres > OS_HANDLE_FRIENDLY_NAME_MAX_LENGTH)
        {
            safe_free(&baseHandle);
            return BAD_PARAMETER;
        }
        set_Device_Handle_Friendly_Name(device, friendlyName);
    }
#    else  //_WIN32
    M_USE_UNUSED(intelLun);
    M_USE_UNUSED(intelPathID);
    M_USE_UNUSED(intelTargetID);
    if (baseHandle && safe_strlen(baseHandle) > 0 && !intelNVMe)
    {
        DECLARE_ZERO_INIT_ARRAY(char, friendlyName, OS_HANDLE_FRIENDLY_NAME_MAX_LENGTH);
        int snprintfres =
            snprintf_err_handle(friendlyName, OS_HANDLE_FRIENDLY_NAME_MAX_LENGTH,
                                CSMI_HANDLE_BASE_NAME ":%" PRIu32 ":%" PRIu32 ":%" PRIu32 ":%" PRIu32 ":%s",
                                controllerNum, portID, phyID, lun, baseHandle);
        if (snprintfres < 1 || snprintfres > OS_HANDLE_FRIENDLY_NAME_MAX_LENGTH)
        {
            safe_free(&baseHandle);
            return BAD_PARAMETER;
        }
        set_Device_Handle_Friendly_Name(device, friendlyName);
    }
    else
    {
        safe_free(&baseHandle);
        return BAD_PARAMETER;
    }
#    endif //_WIN32
    safe_free(&baseHandle);
#    if defined(CSMI_DEBUG)
    print_str("GRD: Opening low-level device handle\n");
#    endif // CSMI_DEBUG
#    if defined(_WIN32)
    DECLARE_ZERO_INIT_ARRAY(TCHAR, device_name, CSMI_WIN_MAX_DEVICE_NAME_LENGTH);
    CONST TCHAR* ptrDeviceName = &device_name[0];
#        if IS_MSVC_VERSION(MSVC_2015)
    _stprintf_s(device_name, CSMI_WIN_MAX_DEVICE_NAME_LENGTH, TEXT("\\\\.\\SCSI") TEXT("%") TEXT(PRIu32) TEXT(":"),
                controllerNum);
#        else
    _stprintf_s(device_name, CSMI_WIN_MAX_DEVICE_NAME_LENGTH, TEXT("\\\\.\\SCSI") TEXT("%") TEXT("I32u") TEXT(":"),
                controllerNum);
#        endif //_MSC_VER && _MSC_VER < VS2015
    // lets try to open the device.
    device->os_info.fd = CreateFile(ptrDeviceName,
                                    GENERIC_WRITE | GENERIC_READ, // FILE_ALL_ACCESS,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, M_NULLPTR, OPEN_EXISTING,
#        if !defined(WINDOWS_DISABLE_OVERLAPPED)
                                    FILE_FLAG_OVERLAPPED,
#        else  //! WINDOWS_DISABLE_OVERLAPPED
                                    0,
#        endif // WINDOWS_DISABLE_OVERLAPPED
                                    M_NULLPTR);
    // DWORD lastError = GetLastError();
    if (device->os_info.fd != INVALID_HANDLE_VALUE)
#    else  //_WIN32
    if (baseHandle != M_NULLPTR && (device->os_info.fd = open(baseHandle, O_RDWR | O_NONBLOCK)) >= 0)
#    endif //_WIN32
    {
#    if defined(CSMI_DEBUG)
        print_str("GRD: Successfully opened handle. Setting up default CSMI info.\n");
#    endif // CSMI_DEBUG
        set_Device_IO_Minimum_Alignment(device, sizeof(void*));
        device->issue_io = C_CAST(issue_io_func, send_CSMI_IO);
        set_Device_DriveType(device, SCSI_DRIVE); // assume SCSI for now. Can be changed later
        set_Device_InterfaceType(device, RAID_INTERFACE);
        device->os_info.csmiDeviceData = M_REINTERPRET_CAST(ptrCsmiDeviceInfo, safe_calloc(1, sizeof(csmiDeviceInfo)));
        if (!device->os_info.csmiDeviceData)
        {
#    if defined(CSMI_DEBUG)
            print_str("GRD: Failed to allocate csmiDeviceInfo structure\n");
#    endif // CSMI_DEBUG
            return MEMORY_FAILURE;
        }
        device->os_info.csmiDeviceData->csmiDevHandle       = device->os_info.fd;
        device->os_info.csmiDeviceData->controllerNumber    = controllerNum;
        device->os_info.csmiDeviceData->csmiDeviceInfoValid = true;
        // we were able to open the requested handle...now it's time to collect some information we'll need to save for
        // this device so we can talk to it later. get some controller/driver into then start checking for connected
        // ports and increment the counter.
        CSMI_SAS_DRIVER_INFO_BUFFER driverInfo;
#    if defined(CSMI_DEBUG)
        print_str("GRD: Getting driver info\n");
#    endif // CSMI_DEBUG
        if (SUCCESS == csmi_Get_Driver_Info(device->os_info.csmiDeviceData->csmiDevHandle,
                                            device->os_info.csmiDeviceData->controllerNumber, &driverInfo, device))
        {
            device->os_info.csmiDeviceData->csmiMajorVersion = driverInfo.Information.usCSMIMajorRevision;
            device->os_info.csmiDeviceData->csmiMinorVersion = driverInfo.Information.usCSMIMinorRevision;
            // TODO: If this is an Intel RST driver, check the name and additionally check to see if it supports the
            // Intel IOCTLs NOTE: If it's an Intel NVMe, then we need to special case some of the below IOCTLs since it
            // won't respond the same...
            device->os_info.csmiDeviceData->securityAccess = get_CSMI_Security_Access(C_CAST(
                char*, driverInfo.Information
                           .szName)); // With this, we could add some intelligence to when commands are supported or
                                      // not, at least under Windows, but mostly just a placeholder today. - TJE
        }
        else
        {
#    if defined(CSMI_DEBUG)
            print_str("GRD: CSMI get device failure due to driver info failure\n");
#    endif // CSMI_DEBUG
            ret = FAILURE;
        }
        CSMI_SAS_CNTLR_CONFIG_BUFFER ctrlConfig;
#    if defined(CSMI_DEBUG)
        print_str("GRD: Getting controller config\n");
#    endif // CSMI_DEBUG
        if (SUCCESS == csmi_Get_Controller_Configuration(device->os_info.csmiDeviceData->csmiDevHandle,
                                                         device->os_info.csmiDeviceData->controllerNumber, &ctrlConfig,
                                                         device))
        {
            device->os_info.csmiDeviceData->controllerFlags = ctrlConfig.Configuration.uControllerFlags;
        }
        else
        {
#    if defined(CSMI_DEBUG)
            print_str("GRD: CSMI get device failure due to controller config failure\n");
#    endif // CSMI_DEBUG
            ret = FAILURE;
        }

#    if defined(_WIN32) && defined(ENABLE_INTEL_RST)
        if (intelNVMe)
        {
#        if defined(CSMI_DEBUG)
            print_str("GRD: Setting Intel NVMe function pointers\n");
#        endif // CSMI_DEBUG
            set_Device_DriveType(device, NVME_DRIVE);
            device->issue_io      = C_CAST(issue_io_func, send_Intel_NVM_SCSI_Command);
            device->issue_nvme_io = C_CAST(issue_io_func, send_Intel_NVM_Command);
            device->os_info.csmiDeviceData->intelRSTSupport.intelRSTSupported = true;
            device->os_info.csmiDeviceData->intelRSTSupport.nvmePassthrough   = true;
            device->os_info.csmiDeviceData->scsiAddressValid                  = true;
            device->os_info.csmiDeviceData->scsiAddress.hostIndex             = C_CAST(uint8_t, controllerNum);
            device->os_info.csmiDeviceData->scsiAddress.lun                   = C_CAST(uint8_t, *intelLun);
            device->os_info.csmiDeviceData->scsiAddress.pathId                = C_CAST(uint8_t, *intelPathID);
            device->os_info.csmiDeviceData->portIdentifier                    = C_CAST(uint8_t, portID);
            device->os_info.csmiDeviceData->phyIdentifier                     = C_CAST(uint8_t, phyID);
            device->os_info.csmiDeviceData->scsiAddress.targetId              = C_CAST(uint8_t, *intelTargetID);
            device->drive_info.namespaceID = *intelLun + 1; // LUN is 0 indexed, whereas namespaces start at 1.
        }
        else
#    endif //_WIN32 && ENABLE_INTEL_RST
        {
            device->os_info.csmiDeviceData->portIdentifier = C_CAST(uint8_t, portID);
            device->os_info.csmiDeviceData->phyIdentifier  = C_CAST(uint8_t, phyID);
            // read phy info and match the provided port and phy identifier values with the phy data to store sasAddress
            // since it may be needed later.
            CSMI_SAS_PHY_INFO_BUFFER phyInfo;
#    if defined(CSMI_DEBUG)
            print_str("GRD: Getting phy info\n");
#    endif // CSMI_DEBUG
           // NOTE: AMD's rcraid driver seems to treat non-raid drives slightly different in the phy info output. In the
           // case I observed, the raid drives were in the phy info, but the
           //       non-RAID drive was not shown here at all. However in the RAID IOCTLs, it does show as a separate
           //       single drive raid (but no MN or SN info to match to it). So it does not appear possible to issue a
           //       CSMI passthrough command to non-raid drives. This is completely opposite of what the Intel drivers
           //       do. Intel's drivers show every drive attached, RAID or non-RAID in the phy info. This may be
           //       something we want to detect in the future to reduce the number of IOCTLs sent, but for now, it works
           //       ok. We can optimize this more later. -TJE
            if (SUCCESS == csmi_Get_Phy_Info(device->os_info.csmiDeviceData->csmiDevHandle,
                                             device->os_info.csmiDeviceData->controllerNumber, &phyInfo, device))
            {
                // Using the data we've already gotten, we need to save phy identifier, port identifier, port protocol,
                // and SAS address.
                // TODO: Check if we should be using the Identify or Attached structure information to populate the
                // support fields. Identify appears to contain initiator data, and attached seems to include target
                // data... bool foundPhyInfoForDevice = false;
#    if defined(CSMI_DEBUG)
                printf("GRD: Number of phys: %" CPRIu8 "\n", phyInfo.Information.bNumberOfPhys);
#    endif // CSMI_DEBUG
                for (uint8_t portNum = UINT8_C(0); portNum < 32 && portNum < phyInfo.Information.bNumberOfPhys;
                     ++portNum)
                {
#    if defined(CSMI_DEBUG)
                    printf("GRD: Checking for portID and phyID match for port %" PRIu8 "\n", portNum);
                    printf("GRD: phyInfo portID = %" PRIu8 " == %" PRIu32 "\n",
                           phyInfo.Information.Phy[portNum].bPortIdentifier, portID);
                    printf("GRD: phyInfo phyID  = %" PRIu8 " == %" PRIu32 "\n",
                           phyInfo.Information.Phy[portNum].Attached.bPhyIdentifier, phyID);
#    endif // CSMI_DEBUG
                    if ((phyInfo.Information.Phy[portNum].bPortIdentifier == portID &&
                         phyInfo.Information.Phy[portNum].Attached.bPhyIdentifier == phyID) ||
                        (portID == CSMI_SAS_IGNORE_PORT &&
                         phyInfo.Information.Phy[portNum].Attached.bPhyIdentifier == phyID) ||
                        (phyInfo.Information.Phy[portNum].bPortIdentifier == portID &&
                         phyID == CSMI_SAS_USE_PORT_IDENTIFIER))
                    {
#    if defined(CSMI_DEBUG)
                        print_str("GRD: Port and phy ID match found\n");
#    endif // CSMI_DEBUG
                        device->os_info.csmiDeviceData->portProtocol =
                            phyInfo.Information.Phy[portNum].Attached.bTargetPortProtocol;
                        M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(device->os_info.csmiDeviceData->sasAddress, 8,
                                                             phyInfo.Information.Phy[portNum].Attached.bSASAddress, 8),
                                                 "The SAS Address is always 8 bytes so this never fails");
                        // foundPhyInfoForDevice = true;
                        break;
                    }
                }
            }

#    if defined(CSMI_DEBUG)
            print_str("GRD: Done matching phyinfo. Setting up stuff based on protocol\n");
#    endif // CSMI_DEBUG

            // Need to get SASLun from RAID config IF SSP is supported since we need the SAS LUN value for issuing
            // commands This is not needed for other protocols.
            if (device->os_info.csmiDeviceData->portProtocol & CSMI_SAS_PROTOCOL_SSP)
            {
                // Read the RAID config and find the matching device from SAS address. This is needed because SSP
                // passthrough will need the SAS LUN
#    if defined(CSMI_DEBUG)
                print_str("GRD: SSP protocol, looking up SASLun value in RAID config\n");
#    endif // CSMI_DEBUG
                CSMI_SAS_RAID_INFO_BUFFER raidInfo;
#    if defined(CSMI_DEBUG)
                print_str("GRD: Getting RAID info\n");
#    endif // CSMI_DEBUG
                if (SUCCESS == csmi_Get_RAID_Info(device->os_info.csmiDeviceData->csmiDevHandle,
                                                  device->os_info.csmiDeviceData->controllerNumber, &raidInfo, device))
                {
                    bool foundDrive = false;
#    if defined(CSMI_DEBUG)
                    printf("GRD: Got RAID info, checking RAID sets. Number of RAID sets: %" CPRIu32 "\n",
                           raidInfo.Information.uNumRaidSets);
#    endif // CSMI_DEBUG
                    for (uint32_t raidSet = UINT32_C(0); raidSet < raidInfo.Information.uNumRaidSets && !foundDrive;
                         ++raidSet)
                    {
                        // need to parse the RAID info to figure out how much memory to allocate and read the
                        uint32_t raidConfigLength = C_CAST(
                            uint32_t, sizeof(CSMI_SAS_RAID_CONFIG_BUFFER) +
                                          (raidInfo.Information.uMaxDrivesPerSet * sizeof(CSMI_SAS_RAID_DRIVES)));
                        PCSMI_SAS_RAID_CONFIG_BUFFER raidConfig = M_REINTERPRET_CAST(
                            PCSMI_SAS_RAID_CONFIG_BUFFER, safe_calloc(raidConfigLength, sizeof(uint8_t)));
                        if (!raidConfig)
                        {
                            return MEMORY_FAILURE;
                        }
#    if defined(CSMI_DEBUG)
                        printf("GRD: Reading RAID config for raid set %" PRIu32 "\n", raidSet);
#    endif // CSMI_DEBUG
                        if (SUCCESS == csmi_Get_RAID_Config(device->os_info.csmiDeviceData->csmiDevHandle,
                                                            device->os_info.csmiDeviceData->controllerNumber,
                                                            raidConfig, raidConfigLength, raidSet,
                                                            CSMI_SAS_RAID_DATA_DRIVES, device))
                        {
                            // iterate through the drives and find a matching SAS address.
                            // If we find a matching SAS address, we need to check the LUN....since we are only doing
                            // this for SSP, we should be able to use the get SCSI address function and validate that we
                            // have the correct lun.
#    if defined(CSMI_DEBUG)
                            print_str("GRD: Iterating through drives in RAID set\n");
#    endif // CSMI_DEBUG
                            for (uint32_t driveIter = UINT32_C(0);
                                 driveIter < raidConfig->Configuration.bDriveCount &&
                                 driveIter < raidInfo.Information.uMaxDrivesPerSet && !foundDrive;
                                 ++driveIter)
                            {
#    if defined(CSMI_DEBUG)
                                print_str("GRD: Checking for matching SAS address\n");
#    endif // CSMI_DEBUG
                                if (memcmp(raidConfig->Configuration.Drives[driveIter].bSASAddress,
                                           device->os_info.csmiDeviceData->sasAddress, 8) == 0)
                                {
#    if defined(CSMI_DEBUG)
                                    print_str("GRD: Match found!\n");
#    endif // CSMI_DEBUG
           // take the SAS Address and SAS Lun and convert to SCSI Address...this should be supported IF we find a SAS
           // drive.
                                    CSMI_SAS_GET_SCSI_ADDRESS_BUFFER scsiAddress;
#    if defined(CSMI_DEBUG)
                                    print_str("GRD: Calling get SCSI Address\n");
#    endif // CSMI_DEBUG
                                    if (SUCCESS == csmi_Get_SCSI_Address(
                                                       device->os_info.csmiDeviceData->csmiDevHandle,
                                                       device->os_info.csmiDeviceData->controllerNumber, &scsiAddress,
                                                       raidConfig->Configuration.Drives[driveIter].bSASAddress,
                                                       raidConfig->Configuration.Drives[driveIter].bSASLun, device))
                                    {
#    if defined(CSMI_DEBUG)
                                        print_str("GRD: Got SCSI address\n");
#    endif // CSMI_DEBUG
                                        if (scsiAddress.bLun == lun)
                                        {
#    if defined(CSMI_DEBUG)
                                            print_str("GRD: Matching LUN found\n");
#    endif // CSMI_DEBUG
                                            device->os_info.csmiDeviceData->scsiAddress.hostIndex =
                                                scsiAddress.bHostIndex;
                                            device->os_info.csmiDeviceData->scsiAddress.pathId = scsiAddress.bPathId;
                                            device->os_info.csmiDeviceData->scsiAddress.targetId =
                                                scsiAddress.bTargetId;
                                            device->os_info.csmiDeviceData->scsiAddress.lun = scsiAddress.bLun;
                                            M_IGNORE_SAFE_ERRNO_CALL(
                                                safe_memcpy(device->os_info.csmiDeviceData->sasLUN, 8,
                                                            raidConfig->Configuration.Drives[driveIter].bSASLun, 8),
                                                "The SAS Address is always 8 bytes so this never fails");
                                            device->os_info.csmiDeviceData->scsiAddressValid = true;
                                            foundDrive                                       = true;
                                        }
                                    }
                                }
                            }
                        }
                        safe_free_csmi_raid_config(&raidConfig);
                    }
                }
            }

            if ((device->os_info.csmiDeviceData->portProtocol & CSMI_SAS_PROTOCOL_SATA) == 0 &&
                !device->os_info.csmiDeviceData->scsiAddressValid)
            {
                // get scsi address
#    if defined(CSMI_DEBUG)
                print_str("GRD: Calling get SCSI address since it is not valid\n");
#    endif // CSMI_DEBUG
                CSMI_SAS_GET_SCSI_ADDRESS_BUFFER scsiAddress;
                if (SUCCESS == csmi_Get_SCSI_Address(device->os_info.csmiDeviceData->csmiDevHandle,
                                                     device->os_info.csmiDeviceData->controllerNumber, &scsiAddress,
                                                     device->os_info.csmiDeviceData->sasAddress,
                                                     device->os_info.csmiDeviceData->sasLUN, device))
                {
#    if defined(CSMI_DEBUG)
                    print_str("GRD: Got valid SCSI address\n");
#    endif // CSMI_DEBUG
                    device->os_info.csmiDeviceData->scsiAddressValid      = true;
                    device->os_info.csmiDeviceData->scsiAddress.hostIndex = scsiAddress.bHostIndex;
                    device->os_info.csmiDeviceData->scsiAddress.pathId    = scsiAddress.bPathId;
                    device->os_info.csmiDeviceData->scsiAddress.targetId  = scsiAddress.bTargetId;
                    device->os_info.csmiDeviceData->scsiAddress.lun       = scsiAddress.bLun;
                }
            }

            if (device->os_info.csmiDeviceData->portProtocol & CSMI_SAS_PROTOCOL_SATA ||
                device->os_info.csmiDeviceData->portProtocol & CSMI_SAS_PROTOCOL_STP)
            {
#    if defined(CSMI_DEBUG)
                print_str("GRD: Getting SATA signature\n");
#    endif // CSMI_DEBUG
                CSMI_SAS_SATA_SIGNATURE_BUFFER signature;
                set_Device_DriveType(device, ATA_DRIVE);
                // get sata signature fis and set pmport
                if (SUCCESS == csmi_Get_SATA_Signature(device->os_info.csmiDeviceData->csmiDevHandle,
                                                       device->os_info.csmiDeviceData->controllerNumber, &signature,
                                                       device->os_info.csmiDeviceData->phyIdentifier, device))
                {
#    if defined(CSMI_DEBUG)
                    print_str("GRD: Got SATA signature\n");
#    endif // CSMI_DEBUG
                    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(&device->os_info.csmiDeviceData->signatureFIS,
                                                         sizeof(sataD2HFis), &signature.Signature.bSignatureFIS,
                                                         sizeof(sataD2HFis)),
                                             "This copy will always succeed due to signatureFIS being the same "
                                             "structure on both sides and therefore equivalent in size");
                    device->os_info.csmiDeviceData->signatureFISValid = true;
                    device->os_info.csmiDeviceData->sataPMPort =
                        M_Nibble0(device->os_info.csmiDeviceData->signatureFIS
                                      .byte1); // lower nibble of this byte holds the port multiplier port that the
                                               // device is attached to...this can help route the FIS properly
                }
            }

            // Need to check for Intel IOCTL support on SATA drives so we can send the Intel FWDL ioctls instead of
            // passthrough.
            if (strncmp(C_CAST(const char*, driverInfo.Information.szName), "iaStorA", 7) == 0)
            {
                // This is an intel driver.
#    if defined(CSMI_DEBUG)
                print_str("GRD: Detected Intel driver.\n");
#    endif // CSMI_DEBUG
           // There is a way to get path-target-lun data from the SAS address if the other IOCTLs didn't work (which
           // they don't seem to support this translation anyways)
                if (!device->os_info.csmiDeviceData->scsiAddressValid)
                {
#    if defined(CSMI_DEBUG)
                    print_str("GRD: Manually setting SCSI address for Intel driver\n");
#    endif // CSMI_DEBUG
           // convert SAS address to SCSI address using proprietary intel formatting since IOCTLs above didn't work or
           // weren't used. NOTE: This is only valid for the noted driver. Previous versions used different formats for
           // sasAddress that don't support firmware update IOCTLs, and are not supported - TJE
                    device->os_info.csmiDeviceData->scsiAddress.lun = device->os_info.csmiDeviceData->sasAddress[0];
                    device->os_info.csmiDeviceData->scsiAddress.targetId =
                        device->os_info.csmiDeviceData->sasAddress[1];
                    device->os_info.csmiDeviceData->scsiAddress.pathId = device->os_info.csmiDeviceData->sasAddress[2];
                    device->os_info.csmiDeviceData->scsiAddressValid   = true;
                }
            }
        }
#    if defined(CSMI_DEBUG)
        print_str("GRD: Initialization of structures completed. Calling fill drive info\n");
#    endif // CSMI_DEBUG
        ret = fill_Drive_Info_Data(device);
#    if defined(CSMI_DEBUG)
        printf("GRD: Fill drive info returned %d\n", ret);
#    endif // CSMI_DEBUG
    }
    return ret;
}

OPENSEA_TRANSPORT_API bool is_CSMI_Handle(const char* M_NONNULL filename)
{
    bool isCSMI = false;
    // TODO: Expand this check to make sure all necessary parts of handle are present???
    if (strstr(filename, CSMI_HANDLE_BASE_NAME))
    {
        isCSMI = true;
    }
    return isCSMI;
}

// There are 2 possible keys depending on if this is a port or miniport driver.
// Miniport will use an ASCII string in DriverParameter for CSMI=accessLevel
// Storport will use a DWORD named CSMI set to a value between 0 and 3 (0=no access, 3 = full access)
// The following link describes where to find the DriverParameter key:
// https://learn.microsoft.com/en-us/windows-hardware/drivers/storage/registry-entries-for-storport-miniport-drivers
// Miniport scope: HKLM\System\CurrentControlSet\Services<miniport name>\Parameters\Device
// Adapter scope:  HKLM\System\CurrentControlSet\Services<miniport name>\Parameters\Device<adapter#>
// Storport key location
// HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\<PortDriverName>\Parameters\CSMI = dword value
OPENSEA_TRANSPORT_API eCSMISecurityAccess get_CSMI_Security_Access(const char* M_NONNULL driverName)
{
    eCSMISecurityAccess access = CSMI_SECURITY_ACCESS_NONE;
#    if defined(_WIN32)
    if (strstr(driverName, "iaStor")) // Expand this list as other drives not using these registry keys are found-TJE
    {
        // Intel's driver does not use these registry keys
        access = CSMI_SECURITY_ACCESS_FULL;
    }
    else
    {
        HKEY         keyHandle;
        const TCHAR* baseRegKeyPath          = TEXT("SYSTEM\\CurrentControlSet\\Services\\");
        const TCHAR* paramRegKeyPath         = TEXT("\\Parameters");
        size_t       tdriverNameLength       = (safe_strlen(driverName) + 1) * sizeof(TCHAR);
        size_t       registryKeyStringLength = _tcslen(baseRegKeyPath) + tdriverNameLength + _tcslen(paramRegKeyPath);
        TCHAR*       registryKey = M_REINTERPRET_CAST(TCHAR*, safe_calloc(registryKeyStringLength, sizeof(TCHAR)));
        TCHAR*       tdriverName = M_REINTERPRET_CAST(TCHAR*, safe_calloc(tdriverNameLength, sizeof(TCHAR)));
        if (tdriverName)
        {
            _stprintf_s(tdriverName, tdriverNameLength, TEXT("%hs"), driverName);
        }
        if (registryKey)
        {
            _stprintf_s(registryKey, registryKeyStringLength, TEXT("%s%s%s"), baseRegKeyPath, tdriverName,
                        paramRegKeyPath);
        }
        if (tdriverName && registryKey && _tcslen(tdriverName) > 0 && _tcslen(registryKey) > 0)
        {
            LSTATUS openKeyStatus = RegOpenKeyEx(HKEY_LOCAL_MACHINE, registryKey, 0, KEY_READ, &keyHandle);
            if (ERROR_SUCCESS == openKeyStatus)
            {
                // Found the driver's parameters. Now search for CSMI DWORD for port drivers
                DWORD storportdataLen = DWORD_C(4);
                DECLARE_ZERO_INIT_ARRAY(BYTE, storportregData, 4);
                const TCHAR* storportvalueName = TEXT("CSMI");
                DWORD        storportvalueType = REG_DWORD;
                LSTATUS regQueryStatus = RegQueryValueEx(keyHandle, storportvalueName, M_NULLPTR, &storportvalueType,
                                                         storportregData, &storportdataLen);
                if (ERROR_SUCCESS == regQueryStatus)
                {
                    int32_t dwordVal = C_CAST(int32_t, M_BytesTo4ByteValue(storportregData[3], storportregData[2],
                                                                           storportregData[1], storportregData[0]));
                    switch (dwordVal)
                    {
                    case 0:
                        access = CSMI_SECURITY_ACCESS_NONE;
                        break;
                    case 1:
                        access = CSMI_SECURITY_ACCESS_RESTRICTED;
                        break;
                    case 2:
                        access = CSMI_SECURITY_ACCESS_LIMITED;
                        break;
                    case 3:
                    default:
                        access = CSMI_SECURITY_ACCESS_FULL;
                        break;
                    }
                    RegCloseKey(keyHandle);
                }
                else if (ERROR_FILE_NOT_FOUND == regQueryStatus)
                {
                    RegCloseKey(keyHandle);
                    // the CSMI key did not exist. Check for miniport/adapter keys
                    // No port driver key found. Check for the miniport driver key in DriverParameter for Device or
                    // Device#
                    const TCHAR* paramDeviceKeyPath       = TEXT("\\Device");
                    size_t       paramDeviceKeyPathLength = _tcsclen(paramDeviceKeyPath);
                    registryKeyStringLength +=
                        paramDeviceKeyPathLength +
                        3; // Adding 3 for if we need to check for a device number (adapter number)
                    TCHAR* temp = safe_realloc(registryKey, registryKeyStringLength * sizeof(TCHAR));
                    if (temp)
                    {
                        registryKey = temp;
                        _stprintf_s(registryKey, registryKeyStringLength, TEXT("%s%s%s%s"), baseRegKeyPath, tdriverName,
                                    paramRegKeyPath, paramDeviceKeyPath);
                        if (ERROR_SUCCESS == RegOpenKeyEx(HKEY_LOCAL_MACHINE, registryKey, 0, KEY_READ, &keyHandle))
                        {
                            DWORD        dataLen   = DWORD_C(0);
                            BYTE*        regData   = M_NULLPTR; // will be allocated to correct length
                            const TCHAR* valueName = TEXT("DriverParameter");
                            DWORD        valueType = REG_SZ;
                            regQueryStatus =
                                RegQueryValueEx(keyHandle, valueName, M_NULLPTR, &valueType, regData, &dataLen);
                            if (regQueryStatus ==
                                ERROR_SUCCESS) // since we had no memory allocated, this returned success rather than
                                               // ERROR_MORE_DATA so we can go and allocate then read it.-TJE
                            {
                                // found, now allocate memory
                                regData = safe_calloc(dataLen, sizeof(BYTE));
                                if (regData)
                                {
                                    regQueryStatus =
                                        RegQueryValueEx(keyHandle, valueName, M_NULLPTR, &valueType, regData, &dataLen);
                                    if (regQueryStatus == ERROR_SUCCESS)
                                    {
                                        // now interpret the regData as a string
                                        TCHAR* driverParamterVal = C_CAST(TCHAR*, regData);
                                        TCHAR* csmiConfig        = _tcsstr(driverParamterVal, TEXT("CSMI="));
                                        if (csmiConfig)
                                        {
                                            // interpret the value and set proper level
                                            // Possible values are "None, Restricted, Limited, Full"
                                            // Note: Case sensitive match for now. Switch to _tcsnicmp if needing to
                                            // eliminate case sensitivity-TJE
                                            if (0 == _tcsncmp(csmiConfig, TEXT("CSMI=None"), 9))
                                            {
                                                access = CSMI_SECURITY_ACCESS_NONE;
                                            }
                                            else if (0 == _tcsncmp(csmiConfig, TEXT("CSMI=Restricted"), 15))
                                            {
                                                access = CSMI_SECURITY_ACCESS_RESTRICTED;
                                            }
                                            else if (0 == _tcsncmp(csmiConfig, TEXT("CSMI=Limited"), 12))
                                            {
                                                access = CSMI_SECURITY_ACCESS_LIMITED;
                                            }
                                            else if (0 == _tcsncmp(csmiConfig, TEXT("CSMI=Full"), 9))
                                            {
                                                access = CSMI_SECURITY_ACCESS_FULL;
                                            }
                                            else
                                            {
                                                access = CSMI_SECURITY_ACCESS_LIMITED;
                                            }
                                        }
                                        else
                                        {
                                            // No CSMI level specified
                                            access = CSMI_SECURITY_ACCESS_LIMITED;
                                        }
                                        safe_free(&regData);
                                    }
                                }
                            }
                            else if (regQueryStatus == ERROR_FILE_NOT_FOUND)
                            {
                                // No driver parameter
                                access = CSMI_SECURITY_ACCESS_LIMITED;
                            }
                            RegCloseKey(keyHandle);
                        }
                    }
                }
                else
                {
                    access = CSMI_SECURITY_ACCESS_LIMITED;
                }
            }
            else
            {
                // This shouldn't happen, but it could happen...setting Limited for now - TJE
                access = CSMI_SECURITY_ACCESS_LIMITED;
            }
        }
        safe_free(&tdriverName);
        safe_free(&registryKey);
    }
#    else // not windows, need root, otherwise not available at all. Return FULL if running as root
    M_USE_UNUSED(driverName);
    if (is_Running_Elevated())
    {
        access = CSMI_SECURITY_ACCESS_FULL;
    }
#    endif
    return access;
}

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
//!   \param[in] flags = eScanFlags based mask to let application control.
//!                      NOTE: currently flags param is not being used.
//!   \param[in] beginningOfList = list of handles to use to check the count. This can prevent duplicate devices if we
//!   know some handles should not be looked at.
//!
//  Exit:
//!   \return SUCCESS - pass, !SUCCESS fail or something went wrong
//
//-----------------------------------------------------------------------------
OPENSEA_TRANSPORT_API eReturnValues get_CSMI_RAID_Device_Count(uint32_t* M_NONNULL            numberOfDevices,
                                                               uint64_t                       flags,
                                                               ptrRaidHandleToScan* M_NONNULL beginningOfList)
{
    CSMI_HANDLE fd = CSMI_INVALID_HANDLE;
#    if defined(_WIN32)
    DECLARE_ZERO_INIT_ARRAY(TCHAR, deviceName, CSMI_WIN_MAX_DEVICE_NAME_LENGTH);
#    else                                            //_WIN32
    DECLARE_ZERO_INIT_ARRAY(char, deviceName, CSMI_NIX_MAX_DEVICE_NAME_LENGTH);
#    endif                                           //_WIN32
    tDevice             dummyDevice           = {0}; // dummy device for function calls
    ptrRaidHandleToScan raidList              = M_NULLPTR;
    ptrRaidHandleToScan previousRaidListEntry = M_NULLPTR;
    uint32_t            controllerNumber      = UINT32_C(0);
    uint32_t            found                 = UINT32_C(0);
    uint32_t            raidConfigDrivesFound = UINT32_C(0);
    uint32_t            phyInfoDrivesFound    = UINT32_C(0);

    dummyDevice.deviceVerbosity = VERBOSITY_DEFAULT; // set default
    if (flags & GET_DEVICE_FUNCS_VERBOSE_COMMAND_NAMES)
    {
        dummyDevice.deviceVerbosity = VERBOSITY_COMMAND_NAMES;
    }
    if (flags & GET_DEVICE_FUNCS_VERBOSE_COMMAND_VERBOSE)
    {
        dummyDevice.deviceVerbosity = VERBOSITY_COMMAND_VERBOSE;
    }
    if (flags & GET_DEVICE_FUNCS_VERBOSE_BUFFERS)
    {
        dummyDevice.deviceVerbosity = VERBOSITY_BUFFERS;
    }
    dummyDevice.verboseOutputStream = stdout; // set output stream for verbose output

#    if defined(CSMI_DEBUG)
    print_str("GDC: Begin\n");
#    endif // CSMI_DEBUG
    if (!beginningOfList || !*beginningOfList)
    {
        // don't do anything. Only scan when we get a list to use.
        // Each OS that want's to do this should generate a list of handles to look for.
#    if defined(CSMI_DEBUG)
        print_str("GDC: no list provided\n");
#    endif // CSMI_DEBUG
        return SUCCESS;
    }

    raidList = *beginningOfList;

    // On non-Windows systems, we also have to check controller numbers...so there is one extra top-level loop for this
    // on these systems.
#    if defined(CSMI_DEBUG)
    print_str("GDC: Beginning iteration of raidList\n");
#    endif // CSMI_DEBUG
    while (raidList)
    {
        bool handleRemoved = false;
        if (raidList->raidHint.csmiRAID || raidList->raidHint.unknownRAID)
        {
#    if defined(_WIN32)
            if (0 > _stprintf_s(deviceName, CSMI_WIN_MAX_DEVICE_NAME_LENGTH, TEXT("%hs"), raidList->handle))
            {
                perror("Error formatting Windows device name during CSMI get_Device_List");
                continue;
            }
            // lets try to open the controller.
            fd = CreateFile(deviceName,
                            GENERIC_WRITE | GENERIC_READ, // FILE_ALL_ACCESS,
                            FILE_SHARE_READ | FILE_SHARE_WRITE, M_NULLPTR, OPEN_EXISTING,
#        if !defined(WINDOWS_DISABLE_OVERLAPPED)
                            FILE_FLAG_OVERLAPPED,
#        else
                            0,
#        endif
                            M_NULLPTR);
            if (fd != INVALID_HANDLE_VALUE)
#    else
            if (0 != safe_strcpy(deviceName, SIZE_OF_STACK_ARRAY(deviceName), raidList->handle))
            {
                perror("Error copying handle value during CSMI get_Device_List (likely truncation)");
                continue;
            }
            if ((fd = open(deviceName, O_RDWR | O_NONBLOCK)) >= 0)
#    endif
            {
#    if defined(CSMI_DEBUG)
                print_str("GDC: Handle valid and opened\n");
#    endif // CSMI_DEBUG
#    if !defined(_WIN32)
                for (controllerNumber = 0; controllerNumber < OPENSEA_MAX_CONTROLLERS; ++controllerNumber)
                {
#    endif
                    // first, check if this handle supports CSMI before we try anything else
                    CSMI_SAS_DRIVER_INFO_BUFFER  driverInfo;
                    CSMI_SAS_CNTLR_CONFIG_BUFFER controllerConfig;
                    CSMI_SAS_CNTLR_STATUS_BUFFER controllerStatus;

                    M_INITIALIZE_STRUCTURE(&driverInfo, sizeof(CSMI_SAS_DRIVER_INFO_BUFFER));
                    M_INITIALIZE_STRUCTURE(&controllerConfig, sizeof(CSMI_SAS_CNTLR_CONFIG_BUFFER));
                    M_INITIALIZE_STRUCTURE(&controllerStatus, sizeof(CSMI_SAS_CNTLR_STATUS_BUFFER));
#    if defined(CSMI_DEBUG)
                    print_str("GDC: Getting controller config, controller status, and driver info\n");
#    endif // CSMI_DEBUG
                    if (SUCCESS == csmi_Get_Basic_Info(fd, controllerNumber, &driverInfo, &controllerConfig,
                                                       &controllerStatus, &dummyDevice))
                    {
#    if defined(CSMI_DEBUG)
                        printf("GDC: Checking controller flags: %" CPRIX32 "h\n",
                               controllerConfig.Configuration.uControllerFlags);
#    endif // CSMI_DEBUG
                        eKnownCSMIDriver knownDriver = get_Known_CSMI_Driver_Type(&driverInfo.Information);
                        // Check if it's a RAID capable controller. We only want to enumerate devices on those in this
                        // function
                        if ((controllerConfig.Configuration.uControllerFlags & CSMI_SAS_CNTLR_SAS_RAID ||
                             controllerConfig.Configuration.uControllerFlags & CSMI_SAS_CNTLR_SATA_RAID ||
                             controllerConfig.Configuration.uControllerFlags & CSMI_SAS_CNTLR_SMART_ARRAY)
                            //&& knownDriver != CSMI_DRIVER_ARCSAS
                        )
                        {
#    if defined(CSMI_DEBUG)
                            print_str("GDC: Getting RAID info\n");
#    endif // CSMI_DEBUG
           // Get RAID info
           // NOTE Adaptec's API doesn't seem to like this. May need to pull phy info instead if this fails. -TJE
                            CSMI_SAS_RAID_INFO_BUFFER csmiRAIDInfo;
                            csmi_Get_RAID_Info(fd, controllerNumber, &csmiRAIDInfo, &dummyDevice);
                            // Get RAID config
#    if defined(CSMI_DEBUG)
                            printf("GDC: Number of RAID sets: %" CPRIu32 "\n", csmiRAIDInfo.Information.uNumRaidSets);
#    endif // CSMI_DEBUG
                            bool raidConfigIncomplete =
                                false; // if a driver has not filled in SASAddress or MN/SN info, then set this to true
                                       // to use the PhyInfo instead. This may also happen for specific drivers in the
                                       // future - TJE
                            // note: not checking raidConfigIncomplete in this loop to assist with some debug output
                            // later. This allows for warning about possible duplicates here. ARCSAS note: Raidsets
                            // start at 1 instead of zero!
                            uint32_t raidSet     = UINT32_C(0);
                            uint32_t numRaidSets = csmiRAIDInfo.Information.uNumRaidSets;
                            if (knownDriver == CSMI_DRIVER_ARCSAS)
                            {
                                raidSet = UINT32_C(1);
                                numRaidSets += UINT32_C(1);
                            }
                            for (; raidSet < numRaidSets; ++raidSet)
                            {
                                // start with a length that adds no padding for extra drives, then reallocate to a new
                                // size when we know the new size
                                uint32_t raidConfigLength = C_CAST(
                                    uint32_t,
                                    sizeof(CSMI_SAS_RAID_CONFIG_BUFFER) +
                                        csmiRAIDInfo.Information.uMaxDrivesPerSet *
                                            sizeof(CSMI_SAS_RAID_DRIVES)); // Intel driver recommends allocating for 8
                                                                           // drives to make sure nothing is missed.
                                                                           // Maybe check if maxdriverperset less than
                                                                           // this to allcoate for 8???
                                PCSMI_SAS_RAID_CONFIG_BUFFER csmiRAIDConfig = C_CAST(
                                    PCSMI_SAS_RAID_CONFIG_BUFFER, safe_calloc(raidConfigLength, sizeof(uint8_t)));
                                if (csmiRAIDConfig)
                                {
#    if defined(CSMI_DEBUG)
                                    print_str("GDC: Getting raid config\n");
#    endif // CSMI_DEBUG
                                    if (SUCCESS == csmi_Get_RAID_Config(fd, controllerNumber, csmiRAIDConfig,
                                                                        raidConfigLength, raidSet,
                                                                        CSMI_SAS_RAID_DATA_DRIVES, &dummyDevice))
                                    {
                                        // make sure we got all the drive information...if now, we need to reallocate
                                        // with some more memory
#    if defined(CSMI_DEBUG)
                                        printf("GDC: Checking drives. Max drives per set: %" CPRIu32
                                               "\tDrive Count: %" CPRIu8 "\n",
                                               csmiRAIDInfo.Information.uMaxDrivesPerSet,
                                               csmiRAIDConfig->Configuration.bDriveCount);
#    endif // CSMI_DEBUG
                                        for (uint32_t iter = UINT32_C(0);
                                             iter < csmiRAIDConfig->Configuration.bDriveCount &&
                                             iter < csmiRAIDInfo.Information.uMaxDrivesPerSet;
                                             ++iter)
                                        {
                                            bool driveInfoValid =
                                                true; // for version 81 and earlier, assume this is true.
#    if defined(CSMI_DEBUG)
                                            printf("GDC: Checking CSMI Revision: %" CPRIu16 ".%" CPRIu16 "\n",
                                                   driverInfo.Information.usCSMIMajorRevision,
                                                   driverInfo.Information.usCSMIMinorRevision);
#    endif // CSMI_DEBUG
                                            if (driverInfo.Information.usCSMIMajorRevision > 0 ||
                                                driverInfo.Information.usCSMIMinorRevision > 81)
                                            {
#    if defined(CSMI_DEBUG)
                                                print_str("GDC: CSMI Minor rev > 81, so checking bDataType\n");
#    endif // CSMI_DEBUG
                                                switch (csmiRAIDConfig->Configuration.bDataType)
                                                {
                                                case CSMI_SAS_RAID_DATA_DRIVES:
                                                    break;
                                                case CSMI_SAS_RAID_DATA_DEVICE_ID:
                                                case CSMI_SAS_RAID_DATA_ADDITIONAL_DATA:
                                                default:
                                                    driveInfoValid = false;
                                                    break;
                                                }
                                            }
                                            if (driveInfoValid)
                                            {
                                                switch (csmiRAIDConfig->Configuration.Drives[iter].bDriveUsage)
                                                {
                                                case CSMI_SAS_DRIVE_CONFIG_NOT_USED:
                                                    // Don't count drives with this flag, because they are not
                                                    // configured in a RAID at this time. We only want those configured
                                                    // in a RAID/RAID-like scenario.
#    if defined(CSMI_DEBUG)
                                                    print_str("GDC: Drive set as not used. Ignoring...\n");
#    endif // CSMI_DEBUG
                                                    break;
                                                case CSMI_SAS_DRIVE_CONFIG_MEMBER:
                                                case CSMI_SAS_DRIVE_CONFIG_SPARE:
                                                case CSMI_SAS_DRIVE_CONFIG_SPARE_ACTIVE:
                                                case CSMI_SAS_DRIVE_CONFIG_SRT_CACHE:
                                                case CSMI_SAS_DRIVE_CONFIG_SRT_DATA:
                                                    ++raidConfigDrivesFound;
                                                    // check if SAS address is non-Zero or if MN/SN are available.
                                                    // removed special intel case since it appears to only work in some
                                                    // configurations for some driver versions
                                                    if (!raidConfigIncomplete &&
                                                        ((is_Empty(csmiRAIDConfig->Configuration.Drives[iter].bModel,
                                                                   40) ||
                                                          is_Empty(
                                                              csmiRAIDConfig->Configuration.Drives[iter].bSerialNumber,
                                                              40)) ||
                                                         is_Empty(
                                                             csmiRAIDConfig->Configuration.Drives[iter].bSASAddress,
                                                             8)))
                                                    {
                                                        raidConfigIncomplete = true;
#    if defined(CSMI_DEBUG)
                                                        print_str(
                                                            "GDC: Detected incomplete raid config data. Will need "
                                                            "phy info to complete count\n");
#    endif // CSMI_DEBUG
                                                    }

#    if defined(CSMI_DEBUG)
                                                    print_str("GDC: Found a drive\n");
#    endif // CSMI_DEBUG
                                                    break;
                                                default:
#    if defined(CSMI_DEBUG)
                                                    printf("GDC: Unknown drive usage: %u. Ignoring...\n",
                                                           csmiRAIDConfig->Configuration.Drives[iter].bDriveUsage);
#    endif // CSMI_DEBUG
                                                    break;
                                                }
                                            }
                                        }
                                    }
                                    else // didn't successfully read a RAID config, which is most likely a driver
                                         // problem. This code requests data that SHOULD be available.
                                    {
                                        raidConfigIncomplete = true;
                                    }
                                    safe_free_csmi_raid_config(&csmiRAIDConfig);
                                }
                            }
                            if (raidConfigIncomplete)
                            {
                                // Need to check the phy info as a fall back since there is not enough information to
                                // uniquely identify all drives attached to this CSMI driver.
                                CSMI_SAS_PHY_INFO_BUFFER phyInfo;
                                M_INITIALIZE_STRUCTURE(&phyInfo, sizeof(CSMI_SAS_PHY_INFO_BUFFER));
#    if defined(CSMI_DEBUG)
                                print_str("GDC: Getting phy info due to incomplete RAID configuration info.\n");
#    endif // CSMI_DEBUG
           // NOTE: AMD's rcraid driver seems to treat non-raid drives slightly different in the phy info output. In the
           // case I observed, the raid drives were in the phy info, but the
           //       non-RAID drive was not shown here at all. However in the RAID IOCTLs, it does show as a separate
           //       single drive raid (but no MN or SN info to match to it). So it does not appear possible to issue a
           //       CSMI passthrough command to non-raid drives. This is completely opposite of what the Intel drivers
           //       do. Intel's drivers show every drive attached, RAID or non-RAID in the phy info. This may be
           //       something we want to detect in the future to reduce the number of IOCTLs sent, but for now, it works
           //       ok. We can optimize this more later. -TJE
                                if (SUCCESS == csmi_Get_Phy_Info(fd, controllerNumber, &phyInfo, &dummyDevice))
                                {
                                    for (uint8_t phyIter = UINT8_C(0);
                                         phyIter < 32 && phyInfoDrivesFound < phyInfo.Information.bNumberOfPhys;
                                         ++phyIter)
                                    {
                                        if (phyInfo.Information.Phy[phyIter].Attached.bDeviceType ==
                                            CSMI_SAS_NO_DEVICE_ATTACHED)
                                        {
                                            continue;
                                        }
#    if defined(CSMI_DEBUG)
                                        print_str("GDC: target port protocol(s): ");
                                        print_CSMI_Port_Protocol(
                                            &dummyDevice,
                                            phyInfo.Information.Phy[phyIter].Attached.bTargetPortProtocol);
#    endif // CSMI_DEBUG
           // Creating a temporary tDevice structure to use for the passthrough commands.-TJE
                                        tDevice tempDevice;
                                        M_INITIALIZE_STRUCTURE(&tempDevice, sizeof(tDevice));
                                        tempDevice.os_info.minimumAlignment =
                                            sizeof(void*); // setting alignment this way to be compatible across OSs
                                                           // since CSMI doesn't really dictate an alignment, but we
                                                           // should set something. - TJE
                                        tempDevice.issue_io = C_CAST(issue_io_func, send_CSMI_IO);
                                        tempDevice.drive_info.drive_type =
                                            SCSI_DRIVE; // assume SCSI for now. Can be changed later
                                        tempDevice.drive_info.interface_type = RAID_INTERFACE;
                                        tempDevice.os_info.csmiDeviceData    = M_REINTERPRET_CAST(
                                            ptrCsmiDeviceInfo, safe_calloc(1, sizeof(csmiDeviceInfo)));
                                        if (!tempDevice.os_info.csmiDeviceData)
                                        {
#    if defined(CSMI_DEBUG)
                                            print_str("GDC: Failed to allocate csmiDeviceInfo structure\n");
#    endif // CSMI_DEBUG
                                            continue;
                                        }
                                        tempDevice.os_info.csmiDeviceData->csmiDevHandle       = fd;
                                        tempDevice.os_info.csmiDeviceData->controllerNumber    = controllerNumber;
                                        tempDevice.os_info.csmiDeviceData->csmiDeviceInfoValid = true;
                                        ScsiIoCtx csmiPTCmd;
                                        M_INITIALIZE_STRUCTURE(&csmiPTCmd, sizeof(ScsiIoCtx));
                                        csmiPTCmd.device        = &tempDevice;
                                        csmiPTCmd.timeout       = DEFAULT_COMMAND_TIMEOUT;
                                        csmiPTCmd.direction     = XFER_DATA_IN;
                                        csmiPTCmd.psense        = tempDevice.drive_info.lastCommandSenseData;
                                        csmiPTCmd.senseDataSize = SPC3_SENSE_LEN;
                                        // Don't have a SAS Address to match to, so we need to send an identify or
                                        // inquiry to the device to see if it is the same MN, then check the SN. NOTE:
                                        // This will not work if we don't already know the sasLUN for SAS drives. SATA
                                        // will be ok though.
                                        tempDevice.os_info.csmiDeviceData->portIdentifier =
                                            phyInfo.Information.Phy[phyIter].bPortIdentifier;
                                        tempDevice.os_info.csmiDeviceData->phyIdentifier =
                                            phyInfo.Information.Phy[phyIter].Attached.bPhyIdentifier;
                                        tempDevice.os_info.csmiDeviceData->portProtocol =
                                            phyInfo.Information.Phy[phyIter].Attached.bTargetPortProtocol;
                                        M_IGNORE_SAFE_ERRNO_CALL(
                                            safe_memcpy(&tempDevice.os_info.csmiDeviceData->sasAddress[0], 8,
                                                        phyInfo.Information.Phy[phyIter].Attached.bSASAddress, 8),
                                            "The SAS Address is always 8 bytes so this never fails");
                                        // Attempt passthrough command and compare identifying data.
                                        // for this to work, SCSIIoCTX structure must be manually defined for what we
                                        // want to do right now and call the CSMI IO directly...not great, but don't
                                        // want to have other force flags elsewhere at the moment- TJE
                                        if (phyInfo.Information.Phy[phyIter].Attached.bTargetPortProtocol &
                                                CSMI_SAS_PROTOCOL_SATA ||
                                            phyInfo.Information.Phy[phyIter].Attached.bTargetPortProtocol &
                                                CSMI_SAS_PROTOCOL_STP)
                                        {
                                            // ATA identify
                                            DECLARE_ZERO_INIT_ARRAY(uint8_t, identifyData, 512);
                                            ataPassthroughCommand identify = create_ata_pio_in_cmd(
                                                &tempDevice, ATA_IDENTIFY, ATA_CMD_TYPE_TASKFILE, 1, identifyData, 512);
                                            csmiPTCmd.pdata       = identifyData;
                                            csmiPTCmd.dataLength  = 512;
                                            csmiPTCmd.pAtaCmdOpts = &identify;
#    if defined(CSMI_DEBUG)
                                            print_str("GDC: Detected SATA protocol. Attempting Identify CMD\n");
#    endif // CSMI_DEBUG
                                            if (SUCCESS == send_CSMI_IO(&csmiPTCmd))
                                            {
#    if defined(CSMI_DEBUG)
                                                print_str("GDC: Identify Successful. Adding to count.\n");
#    endif // CSMI_DEBUG
                                                ++phyInfoDrivesFound;
                                            }
                                            else
                                            {
                                                // possibly an ATAPI drive
                                                identify.tfr.CommandStatus = ATAPI_IDENTIFY;
                                                if (SUCCESS == send_CSMI_IO(&csmiPTCmd))
                                                {
#    if defined(CSMI_DEBUG)
                                                    print_str("GDC: ATAPI Identify Successful\n");
                                                    print_str(
                                                        "GDC: Not adding to the count since ATAPI should use system "
                                                        "handle instead.\n");
#    endif // CSMI_DEBUG
                                                }
                                            }
                                        }
                                        else if (phyInfo.Information.Phy[phyIter].Attached.bTargetPortProtocol &
                                                 CSMI_SAS_PROTOCOL_SSP)
                                        {
                                            // SCSI Inquiry and read unit serial number VPD page
                                            DECLARE_ZERO_INIT_ARRAY(uint8_t, inqData, 96);
                                            DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb, CDB_LEN_6);
                                            cdb[CDB_OPERATION_CODE] = INQUIRY_CMD;
                                            /*if (evpd)
                                            {
                                                cdb[CDB_1] |= BIT0;
                                            }*/
                                            cdb[CDB_2] = 0; // pageCode;
                                            cdb[CDB_3] = M_Byte1(96);
                                            cdb[CDB_4] = M_Byte0(96);
                                            cdb[CDB_5] = 0; // control

                                            csmiPTCmd.cdbLength = CDB_LEN_6;
                                            M_IGNORE_SAFE_ERRNO_CALL(
                                                safe_memcpy(csmiPTCmd.cdb, SCSI_IO_CTX_MAX_CDB_LEN, cdb, 6),
                                                "This copy will always succeed due to csmiPTCmd.cdb being larger than "
                                                "6 bytes");
                                            csmiPTCmd.dataLength = 96;
                                            csmiPTCmd.pdata      = inqData;
#    if defined(CSMI_DEBUG)
                                            print_str("GDC: Detected SSP protocol. Attempting Inquiry\n");
#    endif // CSMI_DEBUG
                                            if (SUCCESS == send_CSMI_IO(&csmiPTCmd))
                                            {
#    if defined(CSMI_DEBUG)
                                                print_str("GDC: Inquiry Successful\n");
#    endif // CSMI_DEBUG
                                                ++phyInfoDrivesFound;
                                            }
                                        }
                                    }
                                }
                                else
                                {
#    if defined(CSMI_DEBUG)
                                    print_str("GDC: Unable to get Phy info! Unrecoverable error.\n");
#    endif // CSMI_DEBUG
                                }
                            }
                        }
                        // printf("Found CSMI Handle: %s\tRemoving from list.\n", raidList->handle);
                        // This was a CSMI handle, remove it from the list!
                        // This will also increment us to the next handle
#    if defined(CSMI_DEBUG)
                        print_str("GDC: Updating the raid list\n");
#    endif // CSMI_DEBUG
                        bool pointerAtBeginningOfRAIDList = raidList == *beginningOfList ? true : false;
                        raidList                          = remove_RAID_Handle(raidList, previousRaidListEntry);
                        if (pointerAtBeginningOfRAIDList)
                        {
                            // if the first entry in the list was removed, we need up update the pointer before we exit
                            // so that the code that called here won't have an invalid pointer
                            *beginningOfList = raidList;
                        }
                        handleRemoved = true;
                        // printf("Handle removed successfully. raidList = %p\n", raidList);
                    }
#    if !defined(_WIN32) // loop through controller numbers
                }
#    endif
            }
            // close handle to the controller
#    if defined(_WIN32)
            if (fd != INVALID_HANDLE_VALUE)
            {
                CloseHandle(fd);
            }
#    else
            if (fd > 0)
            {
                close(fd);
            }
#    endif
        }
        if (!handleRemoved)
        {
            previousRaidListEntry =
                raidList; // store handle we just looked at in case we need to remove one from the list
            // increment to next element in the list
            raidList = raidList->next;
        }
    }
    found = raidConfigDrivesFound;
    if (phyInfoDrivesFound > raidConfigDrivesFound)
    {
        print_str(
            "WARNING: Possible duplicate devices found due to incomplete RAID config response from CSMI driver\n");
        found = phyInfoDrivesFound;
    }
    *numberOfDevices = found;
#    if defined(CSMI_DEBUG)
    printf("GDC: Returning CSMI count as %d\n", found);
#    endif // CSMI_DEBUG
    return SUCCESS;
}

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
//!   \param[in]  versionBlock = versionBlock structure filled in by application for
//!                              sanity check by library.
//!   \param[in] flags = eScanFlags based mask to let application control.
//!                      NOTE: currently flags param is not being used.
//!
//  Exit:
//!   \return SUCCESS - pass, WARN_NOT_ALL_DEVICES_ENUMERATED - some deviec had trouble being enumerated.
//!                     Validate that it's drive_type is not UNKNOWN_DRIVE, !SUCCESS fail or something went wrong
//
//-----------------------------------------------------------------------------
OPENSEA_TRANSPORT_API eReturnValues get_CSMI_RAID_Device_List(tDevice* M_NONNULL const       ptrToDeviceList,
                                                              uint32_t                       sizeInBytes,
                                                              versionBlock                   ver,
                                                              uint64_t                       flags,
                                                              ptrRaidHandleToScan* M_NONNULL beginningOfList)
{
    eReturnValues returnValue     = SUCCESS;
    uint32_t      numberOfDevices = UINT32_C(0);
    CSMI_HANDLE   fd              = CSMI_INVALID_HANDLE;
#    if defined(_WIN32)
    DECLARE_ZERO_INIT_ARRAY(TCHAR, deviceName, CSMI_WIN_MAX_DEVICE_NAME_LENGTH);
#    else
    DECLARE_ZERO_INIT_ARRAY(char, deviceName, CSMI_NIX_MAX_DEVICE_NAME_LENGTH);
#    endif

#    if defined(CSMI_DEBUG)
    print_str("GDL: Begin\n");
#    endif // CSMI_DEBUG
    if (!beginningOfList || !*beginningOfList)
    {
        // don't do anything. Only scan when we get a list to use.
        // Each OS that want's to do this should generate a list of handles to look for.
#    if defined(CSMI_DEBUG)
        print_str("GDL: no list provided\n");
#    endif // CSMI_DEBUG
        return SUCCESS;
    }

    if (ptrToDeviceList == M_NULLPTR || sizeInBytes == 0)
    {
#    if defined(CSMI_DEBUG)
        print_str("GDL: Invalid size for list\n");
#    endif // CSMI_DEBUG
        returnValue = BAD_PARAMETER;
    }
    else if ((!(validate_Device_Struct(ver))))
    {
#    if defined(CSMI_DEBUG)
        print_str("GDL: Invalid device structure\n");
#    endif // CSMI_DEBUG
        returnValue = LIBRARY_MISMATCH;
    }
    else
    {
        tDevice*            d                     = M_NULLPTR;
        ptrRaidHandleToScan raidList              = *beginningOfList;
        ptrRaidHandleToScan previousRaidListEntry = M_NULLPTR;
        uint32_t            controllerNumber      = UINT32_C(0);
        uint32_t            found                 = UINT32_C(0);
        uint32_t            failedGetDeviceCount  = UINT32_C(0);
        numberOfDevices                           = sizeInBytes / sizeof(tDevice);
        d                                         = ptrToDeviceList;

        // On non-Windows systems, we also have to check controller numbers...so there is one extra top-level loop for
        // this on these systems.
#    if defined(CSMI_DEBUG)
        print_str("GDL: beginning scan of raid list\n");
#    endif // CSMI_DEBUG
        while (raidList && found < numberOfDevices)
        {
            bool handleRemoved = false;
            if (raidList->raidHint.csmiRAID || raidList->raidHint.unknownRAID)
            {
                eCSMISecurityAccess csmiAccess = CSMI_SECURITY_ACCESS_NONE; // only really needed in Windows - TJE
#    if defined(_WIN32)
                // Get the controller number from the scsi handle since we need it later!
                char* endHandle      = M_NULLPTR;
                char* scanhandle     = raidList->handle;
                char* scsiPortHandle = strstr(scanhandle, "\\\\.\\SCSI");
                if (scsiPortHandle)
                {
                    scanhandle += safe_strlen("\\\\.\\SCSI");
                    unsigned long ctrlnum = 0UL;
                    if (0 != safe_strtoul(&ctrlnum, scanhandle, &endHandle, BASE_10_DECIMAL))
                    {
                        return FAILURE;
                    }
                    if (endHandle && safe_strlen(endHandle) >= SIZE_T_C(1))
                    {
                        if (strcmp(endHandle, ":") != 0)
                        {
                            return FAILURE;
                        }
                    }
                    controllerNumber = C_CAST(uint32_t, ctrlnum);
                }
                else
                {
                    printf("WARNING: Unable to scan controller number! raid handle = %s\n", raidList->handle);
                }

                if (0 > _stprintf_s(deviceName, CSMI_WIN_MAX_DEVICE_NAME_LENGTH, TEXT("%hs"), raidList->handle))
                {
                    perror("Error formatting Windows device name during CSMI get_Device_List");
                    continue;
                }
                // lets try to open the controller.
                fd = CreateFile(deviceName,
                                GENERIC_WRITE | GENERIC_READ, // FILE_ALL_ACCESS,
                                FILE_SHARE_READ | FILE_SHARE_WRITE, M_NULLPTR, OPEN_EXISTING,
#        if !defined(WINDOWS_DISABLE_OVERLAPPED)
                                FILE_FLAG_OVERLAPPED,
#        else  // WINDOWS_DISABLE_OVERLAPPED
                                0,
#        endif // WINDOWS_DISABLE_OVERLAPPED
                                M_NULLPTR);
                if (fd != INVALID_HANDLE_VALUE)
#    else  //_WIN32
                if (0 != safe_strcpy(deviceName, CSMI_NIX_MAX_DEVICE_NAME_LENGTH, raidList->handle))
                {
                    perror("Error copying handle value during CSMI get_Device_List (likely truncation)");
                    continue;
                }
                if ((fd = open(deviceName, O_RDWR | O_NONBLOCK)) >= 0)
#    endif //_WIN32
                {
#    if defined(CSMI_DEBUG)
                    print_str("GDL: Handle valid and opened\n");
#    endif // CSMI_DEBUG
#    if !defined(_WIN32)
                    for (controllerNumber = 0; controllerNumber < OPENSEA_MAX_CONTROLLERS && found < numberOfDevices;
                         ++controllerNumber)
                    {
#    endif //_WIN32
           // first, check if this handle supports CSMI before we try anything else
                        CSMI_SAS_DRIVER_INFO_BUFFER  driverInfo;
                        CSMI_SAS_CNTLR_CONFIG_BUFFER controllerConfig;
                        CSMI_SAS_CNTLR_STATUS_BUFFER controllerStatus;

                        M_INITIALIZE_STRUCTURE(&driverInfo, sizeof(CSMI_SAS_DRIVER_INFO_BUFFER));
                        M_INITIALIZE_STRUCTURE(&controllerConfig, sizeof(CSMI_SAS_CNTLR_CONFIG_BUFFER));
                        M_INITIALIZE_STRUCTURE(&controllerStatus, sizeof(CSMI_SAS_CNTLR_STATUS_BUFFER));

#    if defined(CSMI_DEBUG)
                        print_str("GDL: Getting controller config, controller status, and driver info\n");
#    endif // CSMI_DEBUG
                        if (SUCCESS == csmi_Get_Basic_Info(fd, controllerNumber, &driverInfo, &controllerConfig,
                                                           &controllerStatus, d))
                        {
                            eKnownCSMIDriver knownCSMIDriver = get_Known_CSMI_Driver_Type(&driverInfo.Information);
#    if defined(CSMI_DEBUG)
                            print_str("GDL: Getting driver security access\n");
#    endif // CSMI_DEBUG
                            csmiAccess = get_CSMI_Security_Access(C_CAST(char*, driverInfo.Information.szName));
                            switch (csmiAccess)
                            {
                            case CSMI_SECURITY_ACCESS_NONE:
                                print_str(
                                    "CSMI Security access set to none! Won't be able to properly communicate with "
                                    "the device(s)!\n");
                                break;
                            case CSMI_SECURITY_ACCESS_RESTRICTED:
                                print_str(
                                    "CSMI Security access set to restricted! Won't be able to properly communicate "
                                    "with the device(s)!\n");
                                break;
                            case CSMI_SECURITY_ACCESS_LIMITED:
                                print_str("CSMI Security access set to limited! Won't be able to properly communicate "
                                          "with the device(s)!\n");
                                break;
                            case CSMI_SECURITY_ACCESS_FULL:
                            default:
#    if defined(CSMI_DEBUG)
                                print_str("GDL: Full security access available for this driver\n");
#    endif // CSMI_DEBUG
                                break;
                            }
#    if defined(CSMI_DEBUG)
                            print_str("GDL: Checking controller flags\n");
#    endif // CSMI_DEBUG
           // Check if it's a RAID capable controller. We only want to enumerate devices on those in this function
                            if ((controllerConfig.Configuration.uControllerFlags & CSMI_SAS_CNTLR_SAS_RAID ||
                                 controllerConfig.Configuration.uControllerFlags & CSMI_SAS_CNTLR_SATA_RAID ||
                                 controllerConfig.Configuration.uControllerFlags & CSMI_SAS_CNTLR_SMART_ARRAY) &&
                                knownCSMIDriver != CSMI_DRIVER_ARCSAS)
                            {
                                // Get RAID info & Phy info. Need to match the RAID config (below) to some of the phy
                                // info as best we can...-TJE
#    if defined(_WIN32)
                                bool isIntelDriver = false;
#    endif //_WIN32
                                CSMI_SAS_PHY_INFO_BUFFER  phyInfo;
                                CSMI_SAS_RAID_INFO_BUFFER csmiRAIDInfo;
#    if defined(CSMI_DEBUG)
                                print_str("GDL: getting RAID info\n");
#    endif // CSMI_DEBUG
                                csmi_Get_RAID_Info(fd, controllerNumber, &csmiRAIDInfo, d);
#    if defined(CSMI_DEBUG)
                                print_str("GDL: Getting phy info\n");
#    endif // CSMI_DEBUG
           // NOTE: AMD's rcraid driver seems to treat non-raid drives slightly different in the phy info output. In the
           // case I observed, the raid drives were in the phy info, but the
           //       non-RAID drive was not shown here at all. However in the RAID IOCTLs, it does show as a separate
           //       single drive raid (but no MN or SN info to match to it). So it does not appear possible to issue a
           //       CSMI passthrough command to non-raid drives. This is completely opposite of what the Intel drivers
           //       do. Intel's drivers show every drive attached, RAID or non-RAID in the phy info. This may be
           //       something we want to detect in the future to reduce the number of IOCTLs sent, but for now, it works
           //       ok. We can optimize this more later. -TJE
                                csmi_Get_Phy_Info(fd, controllerNumber, &phyInfo, d);
#    if defined(_WIN32)
                                if (knownCSMIDriver == CSMI_DRIVER_INTEL_RAPID_STORAGE_TECHNOLOGY ||
                                    knownCSMIDriver == CSMI_DRIVER_INTEL_VROC)
                                {
                                    isIntelDriver = true;
                                }
#    endif //_WIN32
           // Get RAID config
#    if defined(CSMI_DEBUG)
                                printf("GDL: Checking RAID configs. Number of RAID sets: %" CPRIu32 "\n",
                                       csmiRAIDInfo.Information.uNumRaidSets);
#    endif // CSMI_DEBUG
                                bool raidInfoIncomplete = false;
                                // array is used to track which phys have already been scanned and matched correctly
                                bool     matchedPhys[32] = {false, false, false, false, false, false, false, false,
                                                            false, false, false, false, false, false, false, false,
                                                            false, false, false, false, false, false, false, false,
                                                            false, false, false, false, false, false, false, false};
                                uint32_t raidSet         = UINT32_C(0);
                                uint32_t numRaidSets     = csmiRAIDInfo.Information.uNumRaidSets;
                                if (knownCSMIDriver == CSMI_DRIVER_ARCSAS)
                                {
                                    raidSet = UINT32_C(1);
                                    numRaidSets += UINT32_C(1);
                                }
                                for (; raidSet < numRaidSets && found < numberOfDevices; ++raidSet)
                                {
                                    // start with a length that adds no padding for extra drives, then reallocate to a
                                    // new size when we know the new size
                                    uint32_t raidConfigLength =
                                        C_CAST(uint32_t, sizeof(CSMI_SAS_RAID_CONFIG_BUFFER) +
                                                             csmiRAIDInfo.Information.uMaxDrivesPerSet *
                                                                 sizeof(CSMI_SAS_RAID_DRIVES));
                                    PCSMI_SAS_RAID_CONFIG_BUFFER csmiRAIDConfig = C_CAST(
                                        PCSMI_SAS_RAID_CONFIG_BUFFER, safe_calloc(raidConfigLength, sizeof(uint8_t)));
                                    if (csmiRAIDConfig)
                                    {
#    if defined(CSMI_DEBUG)
                                        print_str("GDL: getting RAID config\n");
#    endif // CSMI_DEBUG
                                        if (SUCCESS == csmi_Get_RAID_Config(fd, controllerNumber, csmiRAIDConfig,
                                                                            raidConfigLength, raidSet,
                                                                            CSMI_SAS_RAID_DATA_DRIVES, d))
                                        {
#    if defined(CSMI_DEBUG)
                                            printf("GDL: Checking drive usage in each RAID config. Max Drives per set: "
                                                   "%" CPRIu32 "\tDrive Count: %" CPRIu8 "\n",
                                                   csmiRAIDInfo.Information.uMaxDrivesPerSet,
                                                   csmiRAIDConfig->Configuration.bDriveCount);
#    endif // CSMI_DEBUG
           // make sure we got all the drive information...if now, we need to reallocate with some more memory
                                            for (uint32_t iter = UINT32_C(0);
                                                 iter < csmiRAIDConfig->Configuration.bDriveCount &&
                                                 iter < csmiRAIDInfo.Information.uMaxDrivesPerSet &&
                                                 found < numberOfDevices;
                                                 ++iter)
                                            {
                                                bool foundDevice = false;
                                                DECLARE_ZERO_INIT_ARRAY(char, handle, RAID_HANDLE_STRING_MAX_LEN);
                                                bool driveInfoValid =
                                                    true; // for version 81 and earlier, assume this is true.
#    if defined(CSMI_DEBUG)
                                                printf("GDL: Checking CSMI Revision: %" CPRIu16 ".%" CPRIu16 "\n",
                                                       driverInfo.Information.usCSMIMajorRevision,
                                                       driverInfo.Information.usCSMIMinorRevision);
#    endif // CSMI_DEBUG
                                                if (driverInfo.Information.usCSMIMajorRevision > 0 ||
                                                    driverInfo.Information.usCSMIMinorRevision > 81)
                                                {
#    if defined(CSMI_DEBUG)
                                                    print_str("GDL: CSMI Minor rev > 81, so checking bDataType\n");
#    endif // CSMI_DEBUG
                                                    switch (csmiRAIDConfig->Configuration.bDataType)
                                                    {
                                                    case CSMI_SAS_RAID_DATA_DRIVES:
                                                        break;
                                                    case CSMI_SAS_RAID_DATA_DEVICE_ID:
                                                    case CSMI_SAS_RAID_DATA_ADDITIONAL_DATA:
                                                    default:
                                                        driveInfoValid = false;
                                                        break;
                                                    }
                                                }
                                                if (driveInfoValid)
                                                {
                                                    switch (csmiRAIDConfig->Configuration.Drives[iter].bDriveUsage)
                                                    {
                                                    case CSMI_SAS_DRIVE_CONFIG_NOT_USED:
                                                        // Don't count drives with this flag, because they are not
                                                        // configured in a RAID at this time. We only want those
                                                        // configured in a RAID/RAID-like scenario.
#    if defined(CSMI_DEBUG)
                                                        print_str("GDL: Not used. Skipping...\n");
#    endif // CSMI_DEBUG
                                                        break;
                                                    case CSMI_SAS_DRIVE_CONFIG_MEMBER:
                                                    case CSMI_SAS_DRIVE_CONFIG_SPARE:
                                                    case CSMI_SAS_DRIVE_CONFIG_SPARE_ACTIVE:
                                                    case CSMI_SAS_DRIVE_CONFIG_SRT_CACHE:
                                                    case CSMI_SAS_DRIVE_CONFIG_SRT_DATA:
                                                        // Need to setup a handle and try get_Device to see if it works.
                                                        // NOTE: Need to know if on intel AND if model contains "NVMe"
                                                        // because we need to setup that differently to discover it
                                                        // properly
#    if defined(CSMI_DEBUG)
                                                        print_str("GDL: Valid drive to use.\n");
#    endif // CSMI_DEBUG
#    if defined(_WIN32)
                                                        if (isIntelDriver &&
                                                            strncmp(
                                                                C_CAST(
                                                                    const char*,
                                                                    csmiRAIDConfig->Configuration.Drives[iter].bModel),
                                                                "NVMe", 4) == 0)
                                                        {
                                                            // This should only happen on Intel Drivers using SRT
                                                            // The SAS Address holds port-target-lun data in it. NOTE:
                                                            // This is correct for this version of the driver, but this
                                                            // is not necessarily true for previous RST drivers
                                                            // according to documentation received from Intel. -TJE
                                                            uint8_t path   = UINT8_C(0);
                                                            uint8_t target = UINT8_C(0);
                                                            uint8_t lun    = UINT8_C(0);
                                                            lun            = csmiRAIDConfig->Configuration.Drives[iter]
                                                                      .bSASAddress[0];
                                                            target = csmiRAIDConfig->Configuration.Drives[iter]
                                                                         .bSASAddress[1];
                                                            path = csmiRAIDConfig->Configuration.Drives[iter]
                                                                       .bSASAddress[2];
                                                            // don't know which bytes hold target and lun...leaving as
                                                            // zero since they are TECHNICALLY reserved in the
                                                            // documentation
                                                            //\\.\SCSI?: number is needed in windows, this is the
                                                            // controllerNumber in Windows.
                                                            if (0 > snprintf_err_handle(
                                                                        handle, RAID_HANDLE_STRING_MAX_LEN,
                                                                        "csmi:%" CPRIu8 ":N:%" CPRIu8 ":%" CPRIu8
                                                                        ":%" CPRIu8,
                                                                        controllerNumber, path, target, lun))
                                                            {
                                                                perror("Error formatting CSMI Raid handle string\n");
                                                            }
                                                            else
                                                            {
                                                                foundDevice = true;
                                                            }
#        if defined(CSMI_DEBUG)
                                                            printf(
                                                                "GDL: Intel NVMe detected, setting up handle as %s\n",
                                                                handle);
#        endif // CSMI_DEBUG
                                                        }
                                                        else // SAS or SATA drive
#    endif                                                   //_WIN32
                                                        {
#    if defined(CSMI_DEBUG)
                                                            printf("GDL: Standard CSMI detected. Checking phy info. "
                                                                   "Number of Phys: %" CPRIu8 "\n",
                                                                   phyInfo.Information.bNumberOfPhys);
#    endif // CSMI_DEBUG
           // Compare this drive info to phy info as best we can using SASAddress field.
           // NOTE: If this doesn't work on some controllers, then this will get even more complicated as we will need
           // to try other CSMI commands and attempt reading drive identify or inquiry data to make the match
           // correctly!!! Loop through phy info and find matching SAS address...should only occur ONCE even with
           // multiple Luns since they attach to the same Phy
                                                            for (uint8_t phyIter = UINT8_C(0), physFound = UINT8_C(0);
                                                                 !foundDevice && phyIter < UINT8_C(32) &&
                                                                 physFound < phyInfo.Information.bNumberOfPhys;
                                                                 ++phyIter)
                                                            {
#    if defined(CSMI_DEBUG)
                                                                print_str(
                                                                    "GDL: Comparing SAS address to RAID config SAS "
                                                                    "address\n");
#    endif // CSMI_DEBUG
                                                                if (phyInfo.Information.Phy[phyIter]
                                                                        .Attached.bDeviceType ==
                                                                    CSMI_SAS_NO_DEVICE_ATTACHED)
                                                                {
                                                                    // nothing here, so continue
#    if defined(CSMI_DEBUG)
                                                                    printf("GDL: skipping %" PRIu8
                                                                           " as attached data shows no device "
                                                                           "connected.\n",
                                                                           phyIter);
#    endif // CSMI_DEBUG
                                                                    continue;
                                                                }
                                                                ++physFound; // increment since we have found a valid
                                                                             // phy to check information on.
                                                                if (matchedPhys[phyIter] == false)
                                                                {
                                                                    // NOTE: SATA controllers will set SASAddress to
                                                                    // zero (unless It's Intel, they fill this in
                                                                    // anyways), so this is not enough of a check.
                                                                    //       If there is a non-zero SASAddress, use it.
                                                                    //       Otherwise, we need to roll back to matching
                                                                    //       MN, SN, with an Identify command -TJE
                                                                    // Removed special case for Intel since that seems
                                                                    // to only work for specific versions of the drive
                                                                    // and specific configurations.
                                                                    if ((!is_Empty(
                                                                             csmiRAIDConfig->Configuration.Drives[iter]
                                                                                 .bSASAddress,
                                                                             8) &&
                                                                         !is_Empty(phyInfo.Information.Phy[phyIter]
                                                                                       .Attached.bSASAddress,
                                                                                   8) &&
                                                                         memcmp(
                                                                             phyInfo.Information.Phy[phyIter]
                                                                                 .Attached.bSASAddress,
                                                                             csmiRAIDConfig->Configuration.Drives[iter]
                                                                                 .bSASAddress,
                                                                             8) == 0))
                                                                    {
#    if defined(CSMI_DEBUG)
                                                                        print_str(
                                                                            "GDL: Matching SAS address in Phy info "
                                                                            "found\n");
#    endif // CSMI_DEBUG
                                                                        uint8_t lun = UINT8_C(0);
                                                                        if (!is_Empty(csmiRAIDConfig->Configuration
                                                                                          .Drives[iter]
                                                                                          .bSASLun,
                                                                                      8)) // Check if there is a lun
                                                                                          // value...should be zero on
                                                                                          // SATA and single Lun SAS
                                                                                          // drives...otherwise we'll
                                                                                          // need to convert it!
                                                                        {
#    if defined(CSMI_DEBUG)
                                                                            print_str("GDL: Converting SASLun value\n");
#    endif // CSMI_DEBUG
           // This would be a multi-lun SAS drive. This device and the driver should actually be able to translate
           // SASAddress and SASLun to a SCSI address for us.
                                                                            CSMI_SAS_GET_SCSI_ADDRESS_BUFFER
                                                                            scsiAddress;
                                                                            if (SUCCESS ==
                                                                                csmi_Get_SCSI_Address(
                                                                                    fd, controllerNumber, &scsiAddress,
                                                                                    csmiRAIDConfig->Configuration
                                                                                        .Drives[iter]
                                                                                        .bSASAddress,
                                                                                    csmiRAIDConfig->Configuration
                                                                                        .Drives[iter]
                                                                                        .bSASLun,
                                                                                    d))
                                                                            {
                                                                                lun = scsiAddress.bLun;
#    if defined(CSMI_DEBUG)
                                                                                printf("GDL: lun converted to %" PRIu8
                                                                                       "\n",
                                                                                       lun);
#    endif // CSMI_DEBUG
                                                                            }
                                                                            else
                                                                            {
#    if defined(CSMI_DEBUG)
                                                                                print_str(
                                                                                    "GDL: Error converting SASLun "
                                                                                    "to SCSI Address lun!\n");
#    endif // CSMI_DEBUG
                                                                            }
                                                                        }
                                                                        switch (phyInfo.Information.Phy[phyIter]
                                                                                    .Attached.bDeviceType)
                                                                        {
                                                                        case CSMI_SAS_END_DEVICE:
                                                                            foundDevice = true;
                                                                            if (0 > snprintf_err_handle(
                                                                                        handle,
                                                                                        RAID_HANDLE_STRING_MAX_LEN,
                                                                                        "csmi:%" CPRIu8 ":%" CPRIu8
                                                                                        ":%" CPRIu8 ":%" CPRIu8,
                                                                                        controllerNumber,
                                                                                        phyInfo.Information.Phy[phyIter]
                                                                                            .bPortIdentifier,
                                                                                        phyInfo.Information.Phy[phyIter]
                                                                                            .Attached.bPhyIdentifier,
                                                                                        lun))
                                                                            {
                                                                                perror("Error formatting CSMI device "
                                                                                       "handle in GDL");
                                                                            }
#    if defined(CSMI_DEBUG)
                                                                            printf("GDL: End device handle found and "
                                                                                   "set as %s\n",
                                                                                   handle);
#    endif // CSMI_DEBUG
                                                                            matchedPhys[phyIter] = true;
                                                                            break;
                                                                            // NOLINTBEGIN(bugprone-branch-clone)
                                                                        case CSMI_SAS_NO_DEVICE_ATTACHED:
#    if defined(CSMI_DEBUG)
                                                                            print_str("GDL: No device attached. "
                                                                                      "Skipping...\n");
#    endif // CSMI_DEBUG
                                                                            break;
                                                                        case CSMI_SAS_EDGE_EXPANDER_DEVICE:
#    if defined(CSMI_DEBUG)
                                                                            print_str(
                                                                                "GDL: Edge expander. Skipping...\n");
#    endif // CSMI_DEBUG
                                                                            break;
                                                                        case CSMI_SAS_FANOUT_EXPANDER_DEVICE:
#    if defined(CSMI_DEBUG)
                                                                            print_str("GDL: Fanout Expander Device. "
                                                                                      "Skipping...\n");
#    endif // CSMI_DEBUG
                                                                            break;
                                                                        default:
#    if defined(CSMI_DEBUG)
                                                                            printf("GDL: Unknown device type: %" CPRIu8
                                                                                   "\n",
                                                                                   phyInfo.Information.Phy[phyIter]
                                                                                       .Attached.bDeviceType);
#    endif // CSMI_DEBUG
                                                                            break;
                                                                            // NOLINTEND(bugprone-branch-clone)
                                                                        }
                                                                    }
                                                                    else if ((is_Empty(csmiRAIDConfig->Configuration
                                                                                           .Drives[iter]
                                                                                           .bSASAddress,
                                                                                       8) ||
                                                                              is_Empty(phyInfo.Information.Phy[phyIter]
                                                                                           .Attached.bSASAddress,
                                                                                       8)) // SAS address is empty
                                                                             && !is_Empty(csmiRAIDConfig->Configuration
                                                                                              .Drives[iter]
                                                                                              .bModel,
                                                                                          40) &&
                                                                             !is_Empty(csmiRAIDConfig->Configuration
                                                                                           .Drives[iter]
                                                                                           .bSerialNumber,
                                                                                       40)) // MN and SN are NOT empty
                                                                    {
                                                                        // This is most likely a SATA drive on a SATA
                                                                        // controller. Since we do not have a SAS
                                                                        // address to use for matching, we need to issue
                                                                        // an identify command and match the MN and SN.
#    if defined(CSMI_DEBUG)
                                                                        print_str(
                                                                            "GDL: No SASAddress, so matching with "
                                                                            "identify command\n");
#    endif // CSMI_DEBUG
                                                                        DECLARE_ZERO_INIT_ARRAY(char, csmiRaidDevModel,
                                                                                                41);
                                                                        DECLARE_ZERO_INIT_ARRAY(char, csmiRaidDevSerial,
                                                                                                41);
                                                                        if (0 !=
                                                                            safe_strncpy(
                                                                                csmiRaidDevModel, 41,
                                                                                C_CAST(char*,
                                                                                       csmiRAIDConfig->Configuration
                                                                                           .Drives[iter]
                                                                                           .bModel),
                                                                                sizeof(csmiRAIDConfig->Configuration
                                                                                           .Drives[iter]
                                                                                           .bModel)))
                                                                            M_UNLIKELY
                                                                            {
                                                                                perror("Error coping CSMI device data "
                                                                                       "to local memory in GDL");
                                                                            }
                                                                        if (0 !=
                                                                            safe_strncpy(
                                                                                csmiRaidDevSerial, 41,
                                                                                C_CAST(char*,
                                                                                       csmiRAIDConfig->Configuration
                                                                                           .Drives[iter]
                                                                                           .bSerialNumber),
                                                                                sizeof(csmiRAIDConfig->Configuration
                                                                                           .Drives[iter]
                                                                                           .bSerialNumber)))
                                                                            M_UNLIKELY
                                                                            {
                                                                                perror("Error coping CSMI device data "
                                                                                       "to local memory in GDL");
                                                                            }
                                                                        remove_Leading_And_Trailing_Whitespace(
                                                                            csmiRaidDevModel);
                                                                        remove_Leading_And_Trailing_Whitespace(
                                                                            csmiRaidDevSerial);
                                                                        // Creating a temporary tDevice structure to use
                                                                        // for the passthrough commands.-TJE
                                                                        tDevice tempDevice;
                                                                        tempDevice.os_info.minimumAlignment = sizeof(
                                                                            void*); // setting alignment this way to be
                                                                                    // compatible across OSs since CSMI
                                                                                    // doesn't really dictate an
                                                                                    // alignment, but we should set
                                                                                    // something. - TJE
                                                                        tempDevice.issue_io =
                                                                            C_CAST(issue_io_func, send_CSMI_IO);
                                                                        tempDevice.drive_info.drive_type =
                                                                            SCSI_DRIVE; // assume SCSI for now. Can be
                                                                                        // changed later
                                                                        tempDevice.drive_info.interface_type =
                                                                            RAID_INTERFACE;
                                                                        tempDevice.os_info.csmiDeviceData = C_CAST(
                                                                            ptrCsmiDeviceInfo,
                                                                            safe_calloc(1, sizeof(csmiDeviceInfo)));
                                                                        if (!tempDevice.os_info.csmiDeviceData)
                                                                        {
#    if defined(CSMI_DEBUG)
                                                                            print_str("GRL: Failed to allocate "
                                                                                      "csmiDeviceInfo structure\n");
#    endif // CSMI_DEBUG
                                                                            return MEMORY_FAILURE;
                                                                        }
                                                                        tempDevice.os_info.csmiDeviceData
                                                                            ->csmiDevHandle = fd;
                                                                        tempDevice.os_info.csmiDeviceData
                                                                            ->controllerNumber = controllerNumber;
                                                                        tempDevice.os_info.csmiDeviceData
                                                                            ->csmiDeviceInfoValid = true;
                                                                        ScsiIoCtx csmiPTCmd;
                                                                        M_INITIALIZE_STRUCTURE(&csmiPTCmd,
                                                                                               sizeof(ScsiIoCtx));
                                                                        csmiPTCmd.device    = &tempDevice;
                                                                        csmiPTCmd.timeout   = DEFAULT_COMMAND_TIMEOUT;
                                                                        csmiPTCmd.direction = XFER_DATA_IN;
                                                                        csmiPTCmd.psense =
                                                                            tempDevice.drive_info.lastCommandSenseData;
                                                                        csmiPTCmd.senseDataSize = SPC3_SENSE_LEN;
                                                                        // Don't have a SAS Address to match to, so we
                                                                        // need to send an identify or inquiry to the
                                                                        // device to see if it is the same MN, then
                                                                        // check the SN. NOTE: This will not work if we
                                                                        // don't already know the sasLUN for SAS drives.
                                                                        // SATA will be ok though.
                                                                        tempDevice.os_info.csmiDeviceData
                                                                            ->portIdentifier =
                                                                            phyInfo.Information.Phy[phyIter]
                                                                                .bPortIdentifier;
                                                                        tempDevice.os_info.csmiDeviceData
                                                                            ->phyIdentifier =
                                                                            phyInfo.Information.Phy[phyIter]
                                                                                .Attached.bPhyIdentifier;
                                                                        tempDevice.os_info.csmiDeviceData
                                                                            ->portProtocol =
                                                                            phyInfo.Information.Phy[phyIter]
                                                                                .Attached.bTargetPortProtocol;
                                                                        M_IGNORE_SAFE_ERRNO_CALL(
                                                                            safe_memcpy(
                                                                                &tempDevice.os_info.csmiDeviceData
                                                                                     ->sasAddress[0],
                                                                                8,
                                                                                phyInfo.Information.Phy[phyIter]
                                                                                    .Attached.bSASAddress,
                                                                                8),
                                                                            "This copy will always succeed due to "
                                                                            "sasAddress being the same size as the "
                                                                            "source (always 8 bytes)");
                                                                        // Attempt passthrough command and compare
                                                                        // identifying data. for this to work, SCSIIoCTX
                                                                        // structure must be manually defined for what
                                                                        // we want to do right now and call the CSMI IO
                                                                        // directly...not great, but don't want to have
                                                                        // other force flags elsewhere at the moment-
                                                                        // TJE
                                                                        if (phyInfo.Information.Phy[phyIter]
                                                                                    .Attached.bTargetPortProtocol &
                                                                                CSMI_SAS_PROTOCOL_SATA ||
                                                                            phyInfo.Information.Phy[phyIter]
                                                                                    .Attached.bTargetPortProtocol &
                                                                                CSMI_SAS_PROTOCOL_STP)
                                                                        {
                                                                            // ATA identify
                                                                            DECLARE_ZERO_INIT_ARRAY(uint8_t,
                                                                                                    identifyData, 512);
                                                                            ataPassthroughCommand identify =
                                                                                create_ata_pio_in_cmd(
                                                                                    &tempDevice, ATA_IDENTIFY,
                                                                                    ATA_CMD_TYPE_TASKFILE, 1,
                                                                                    identifyData, 512);
                                                                            csmiPTCmd.pdata       = identifyData;
                                                                            csmiPTCmd.dataLength  = 512;
                                                                            csmiPTCmd.pAtaCmdOpts = &identify;
#    if defined(CSMI_DEBUG)
                                                                            print_str("GDL: Detected SATA protocol. "
                                                                                      "Attempting Identify CMD\n");
#    endif // CSMI_DEBUG
                                                                            if (SUCCESS == send_CSMI_IO(&csmiPTCmd))
                                                                            {
                                                                                // compare MN and SN...if match, then we
                                                                                // have found the drive!
                                                                                DECLARE_ZERO_INIT_ARRAY(
                                                                                    char, ataMN,
                                                                                    ATA_IDENTIFY_MN_LENGTH + 1);
                                                                                DECLARE_ZERO_INIT_ARRAY(
                                                                                    char, ataSN,
                                                                                    ATA_IDENTIFY_SN_LENGTH + 1);
                                                                                DECLARE_ZERO_INIT_ARRAY(
                                                                                    char, ataFW,
                                                                                    ATA_IDENTIFY_FW_LENGTH + 1);
                                                                                fill_ATA_Strings_From_Identify_Data(
                                                                                    identifyData, ataMN, ataSN, ataFW);
                                                                                // check for a match
#    if defined(CSMI_DEBUG)
                                                                                print_str("GDL: Identify Successful\n");
#    endif // CSMI_DEBUG
                                                                                if (strstr(ataMN, csmiRaidDevModel) &&
                                                                                    strstr(ataSN, csmiRaidDevSerial))
                                                                                {
                                                                                    // found a match!
#    if defined(CSMI_DEBUG)
                                                                                    print_str("GDL: Found a matching "
                                                                                              "MN/SN!\n");
#    endif // CSMI_DEBUG
                                                                                    if (0 >
                                                                                        snprintf_err_handle(
                                                                                            handle,
                                                                                            RAID_HANDLE_STRING_MAX_LEN,
                                                                                            "csmi:%" CPRIu8 ":%" CPRIu8
                                                                                            ":%" CPRIu8 ":%" CPRIu8,
                                                                                            controllerNumber,
                                                                                            phyInfo.Information
                                                                                                .Phy[phyIter]
                                                                                                .bPortIdentifier,
                                                                                            phyInfo.Information
                                                                                                .Phy[phyIter]
                                                                                                .Attached
                                                                                                .bPhyIdentifier,
                                                                                            0))
                                                                                    {
                                                                                        perror("Error formatting CSMI "
                                                                                               "device handle");
                                                                                    }
                                                                                    matchedPhys[phyIter] = true;
#    if defined(CSMI_DEBUG)
                                                                                    printf("GDL: End device handle "
                                                                                           "found and set as %s\n",
                                                                                           handle);
#    endif // CSMI_DEBUG
                                                                                    foundDevice = true;
                                                                                }
                                                                            }
                                                                            else
                                                                            {
                                                                                // possibly an ATAPI drive
                                                                                identify.tfr.CommandStatus =
                                                                                    ATAPI_IDENTIFY;
                                                                                if (SUCCESS == send_CSMI_IO(&csmiPTCmd))
                                                                                {
                                                                                    // compare MN and SN...if match,
                                                                                    // then we have found the drive!
                                                                                    DECLARE_ZERO_INIT_ARRAY(
                                                                                        char, ataMN,
                                                                                        ATA_IDENTIFY_MN_LENGTH + 1);
                                                                                    DECLARE_ZERO_INIT_ARRAY(
                                                                                        char, ataSN,
                                                                                        ATA_IDENTIFY_SN_LENGTH + 1);
                                                                                    DECLARE_ZERO_INIT_ARRAY(
                                                                                        char, ataFW,
                                                                                        ATA_IDENTIFY_FW_LENGTH + 1);
                                                                                    fill_ATA_Strings_From_Identify_Data(
                                                                                        identifyData, ataMN, ataSN,
                                                                                        ataFW);
                                                                                    // check for a match
#    if defined(CSMI_DEBUG)
                                                                                    print_str("GDL: ATAPI Identify "
                                                                                              "Successful\n");
                                                                                    printf(
                                                                                        "GDL: Not adding to the list "
                                                                                        "since ATAPI should use system "
                                                                                        "handle instead.\n");
#    endif // CSMI_DEBUG
                                                                                    if (strstr(ataMN,
                                                                                               csmiRaidDevModel) &&
                                                                                        strstr(ataSN,
                                                                                               csmiRaidDevSerial))
                                                                                    {
                                                                                        // found a match!
#    if defined(CSMI_DEBUG)
                                                                                        print_str(
                                                                                            "GDL: Found a matching "
                                                                                            "MN/SN!\n");
#    endif // CSMI_DEBUG
                                                                                        if (0 >
                                                                                            snprintf_err_handle(
                                                                                                handle,
                                                                                                RAID_HANDLE_STRING_MAX_LEN,
                                                                                                "csmi:%" CPRIu8
                                                                                                ":%" CPRIu8 ":%" CPRIu8
                                                                                                ":%" CPRIu8,
                                                                                                controllerNumber,
                                                                                                phyInfo.Information
                                                                                                    .Phy[phyIter]
                                                                                                    .bPortIdentifier,
                                                                                                phyInfo.Information
                                                                                                    .Phy[phyIter]
                                                                                                    .Attached
                                                                                                    .bPhyIdentifier,
                                                                                                0))
                                                                                        {
                                                                                            perror(
                                                                                                "Error formatting CSMI "
                                                                                                "device handle");
                                                                                        }
                                                                                        matchedPhys[phyIter] = true;
#    if defined(CSMI_DEBUG)
                                                                                        printf("GDL: End device handle "
                                                                                               "found and set as %s\n",
                                                                                               handle);
#    endif // CSMI_DEBUG
                                                                                    }
                                                                                }
                                                                            }
                                                                        }
                                                                        else if (phyInfo.Information.Phy[phyIter]
                                                                                     .Attached.bTargetPortProtocol &
                                                                                 CSMI_SAS_PROTOCOL_SSP)
                                                                        {
                                                                            // SCSI Inquiry and read unit serial number
                                                                            // VPD page
                                                                            DECLARE_ZERO_INIT_ARRAY(uint8_t, inqData,
                                                                                                    96);
                                                                            DECLARE_ZERO_INIT_ARRAY(uint8_t, cdb,
                                                                                                    CDB_LEN_6);
                                                                            cdb[CDB_OPERATION_CODE] = INQUIRY_CMD;
                                                                            /*if (evpd)
                                                                            {
                                                                                cdb[CDB_1] |= BIT0;
                                                                            }*/
                                                                            cdb[CDB_2] = 0; // pageCode;
                                                                            cdb[CDB_3] = M_Byte1(96);
                                                                            cdb[CDB_4] = M_Byte0(96);
                                                                            cdb[CDB_5] = 0; // control

                                                                            csmiPTCmd.cdbLength = CDB_LEN_6;
                                                                            M_IGNORE_SAFE_ERRNO_CALL(
                                                                                safe_memcpy(csmiPTCmd.cdb,
                                                                                            SCSI_IO_CTX_MAX_CDB_LEN,
                                                                                            cdb, 6),
                                                                                "This copy will always succeed due to "
                                                                                "csmiPTCmd.cdb being larger than 6 "
                                                                                "bytes");
                                                                            csmiPTCmd.dataLength = 96;
                                                                            csmiPTCmd.pdata      = inqData;
#    if defined(CSMI_DEBUG)
                                                                            print_str("GDL: Detected SSP protocol. "
                                                                                      "Attempting Inquiry\n");
#    endif // CSMI_DEBUG
                                                                            if (SUCCESS == send_CSMI_IO(&csmiPTCmd))
                                                                            {
                                                                                // TODO: If this is a multi-LUN device,
                                                                                // this won't currently work and it may
                                                                                // not be possible to make this work if
                                                                                // we got to this case in the first
                                                                                // place. HOPEFULLY the other CSMI
                                                                                // translation IOCTLs just work and this
                                                                                // is unnecessary. - TJE If MN matches,
                                                                                // send inquiry to unit SN vpd page to
                                                                                // confirm we have a matching SN
                                                                                DECLARE_ZERO_INIT_ARRAY(char, inqVendor,
                                                                                                        9);
                                                                                DECLARE_ZERO_INIT_ARRAY(
                                                                                    char, inqProductID, 17);
                                                                                DECLARE_ZERO_INIT_ARRAY(char, vidCatPid,
                                                                                                        41);
                                                                                M_IGNORE_SAFE_ERRNO_CALL(
                                                                                    safe_memcpy(inqVendor, 9,
                                                                                                &inqData[8], 8),
                                                                                    "This copy will always succeed due "
                                                                                    "to inqVendor being a larger size "
                                                                                    "than the source");
                                                                                M_IGNORE_SAFE_ERRNO_CALL(
                                                                                    safe_memcpy(inqProductID, 17,
                                                                                                &inqData[16], 16),
                                                                                    "This copy will always succeed due "
                                                                                    "to inqProductID being a larger "
                                                                                    "size than the source");
                                                                                if (0 != safe_strcpy(vidCatPid, 41,
                                                                                                     inqVendor))
                                                                                    M_UNLIKELY
                                                                                    {
                                                                                        perror("Error coping VID");
                                                                                    }
                                                                                if (0 != safe_strcat(vidCatPid, 41,
                                                                                                     inqProductID))
                                                                                    M_UNLIKELY // concatenate now
                                                                                    // before removing
                                                                                    // spaces-TJE
                                                                                    {
                                                                                        perror("Error concatenating "
                                                                                               "PID to VID");
                                                                                    }
                                                                                {
                                                                                    perror("Error formatting CSMI "
                                                                                           "device handle");
                                                                                }
                                                                                // remove whitespace
                                                                                remove_Leading_And_Trailing_Whitespace(
                                                                                    inqVendor);
                                                                                remove_Leading_And_Trailing_Whitespace(
                                                                                    inqProductID);
                                                                                // remove_Leading_And_Trailing_Whitespace(inqProductRev);
                                                                                remove_Leading_And_Trailing_Whitespace(
                                                                                    vidCatPid);
#    if defined(CSMI_DEBUG)
                                                                                print_str("GDL: Inquiry Successful\n");
#    endif // CSMI_DEBUG
           // For SAS drives, the model is the concatenation of the vendor
           // identification and product identification fields from a standard INQUIRY
#    if defined(CSMI_DEBUG)
                                                                                printf("GDL: Comparing Inq vid cat pid "
                                                                                       "(%s) with csmi model (%s)\n",
                                                                                       vidCatPid, csmiRaidDevSerial);
#    endif // CSMI_DEBUG
                                                                                if (strstr(inqVendor,
                                                                                           csmiRaidDevModel) &&
                                                                                    strstr(
                                                                                        inqProductID,
                                                                                        csmiRaidDevModel)) // check with
                                                                                                           // strstr
                                                                                                           // that both
                                                                                                           // the
                                                                                                           // vendorID
                                                                                                           // and model
                                                                                                           // are found
                                                                                                           // so we
                                                                                                           // don't need
                                                                                                           // to guess
                                                                                                           // on the
                                                                                                           // concatenation-TJE
                                                                                {
#    if defined(CSMI_DEBUG)
                                                                                    print_str("GDL: MN/Vendor match. "
                                                                                              "Checking SN\n");
#    endif // CSMI_DEBUG
           // now read the unit SN VPD page since this matches so far that way we can compare the serial number. Not
           // checking SCSI 2 since every SAS drive *SHOULD* support this.
                                                                                    explicit_zeroes(inqData, 96);
                                                                                    // change CDB to read unit SN page
                                                                                    cdb[CDB_1] |= BIT0;
                                                                                    cdb[CDB_2] = UNIT_SERIAL_NUMBER;
#    if defined(CSMI_DEBUG)
                                                                                    print_str("GDL: Requesting Unit SN "
                                                                                              "page\n");
#    endif // CSMI_DEBUG
                                                                                    if (SUCCESS ==
                                                                                        send_CSMI_IO(&csmiPTCmd))
                                                                                    {
                                                                                        // check the SN
                                                                                        uint16_t serialNumberLength =
                                                                                            M_Min(M_BytesTo2ByteValue(
                                                                                                      inqData[2],
                                                                                                      inqData[3]),
                                                                                                  96) +
                                                                                            1;
                                                                                        char* serialNumber = C_CAST(
                                                                                            char*,
                                                                                            safe_calloc(
                                                                                                serialNumberLength,
                                                                                                sizeof(char)));
                                                                                        if (serialNumber)
                                                                                        {
                                                                                            M_IGNORE_SAFE_ERRNO_CALL(
                                                                                                safe_memcpy(
                                                                                                    serialNumber,
                                                                                                    serialNumberLength,
                                                                                                    &inqData[4],
                                                                                                    serialNumberLength -
                                                                                                        1),
                                                                                                "This copy will always "
                                                                                                "succeed due to "
                                                                                                "serialNumber being a "
                                                                                                "larger size than the "
                                                                                                "source");
                                                                                            if (strcmp(
                                                                                                    serialNumber,
                                                                                                    csmiRaidDevSerial) ==
                                                                                                0)
                                                                                            {
#    if defined(CSMI_DEBUG)
                                                                                                print_str(
                                                                                                    "GDL: Found a "
                                                                                                    "matching SN!\n");
#    endif // CSMI_DEBUG
           // found a match!
                                                                                                foundDevice = true;
                                                                                                if (0 >
                                                                                                    snprintf_err_handle(
                                                                                                        handle,
                                                                                                        RAID_HANDLE_STRING_MAX_LEN,
                                                                                                        "csmi:%" CPRIu8
                                                                                                        ":%" CPRIu8
                                                                                                        ":%" CPRIu8
                                                                                                        ":%" CPRIu8,
                                                                                                        controllerNumber,
                                                                                                        phyInfo
                                                                                                            .Information
                                                                                                            .Phy[phyIter]
                                                                                                            .bPortIdentifier,
                                                                                                        phyInfo
                                                                                                            .Information
                                                                                                            .Phy[phyIter]
                                                                                                            .Attached
                                                                                                            .bPhyIdentifier,
                                                                                                        0))
                                                                                                {
                                                                                                    perror(
                                                                                                        "Error "
                                                                                                        "formatting "
                                                                                                        "CSMI device "
                                                                                                        "handle");
                                                                                                    continue;
                                                                                                }
                                                                                                matchedPhys[phyIter] =
                                                                                                    true;
#    if defined(CSMI_DEBUG)
                                                                                                printf(
                                                                                                    "GDL: End device "
                                                                                                    "handle found and "
                                                                                                    "set as %s\n",
                                                                                                    handle);
#    endif // CSMI_DEBUG
                                                                                            }
                                                                                            safe_free(&serialNumber);
                                                                                        }
                                                                                    }
                                                                                    // else...catastrophic failure? Not
                                                                                    // sure what to do here since this
                                                                                    // should be really rare to begin
                                                                                    // with.
                                                                                }
                                                                            }
                                                                        }
                                                                        safe_free_csmi_dev_info(
                                                                            &tempDevice.os_info.csmiDeviceData);
                                                                    }
                                                                    else if ((is_Empty(csmiRAIDConfig->Configuration
                                                                                           .Drives[iter]
                                                                                           .bSASAddress,
                                                                                       8) ||
                                                                              is_Empty(phyInfo.Information.Phy[phyIter]
                                                                                           .Attached.bSASAddress,
                                                                                       8)) // SAS address is empty
                                                                             && is_Empty(csmiRAIDConfig->Configuration
                                                                                             .Drives[iter]
                                                                                             .bModel,
                                                                                         40) &&
                                                                             !is_Empty(
                                                                                 csmiRAIDConfig->Configuration
                                                                                     .Drives[iter]
                                                                                     .bSerialNumber,
                                                                                 40)) // MN is empty, but SN is not.
                                                                                      // Missing drive from the set.
                                                                    {
                                                                        // in this case the MN is blank, but there is a
                                                                        // SN. So this is likely a case of a missing
                                                                        // drive, so do NOT scan the phyinfo
#    if defined(CSMI_DEBUG)
                                                                        print_str(
                                                                            "GDL: No SAS address and MN is blank, "
                                                                            "but has a SN, so likely a missing "
                                                                            "drive from the RAID set.\n");
#    endif // CSMI_DEBUG
                                                                    }
                                                                    else
                                                                    {
                                                                        raidInfoIncomplete   = true;
                                                                        matchedPhys[phyIter] = false;
#    if defined(CSMI_DEBUG)
                                                                        printf("GDL: Logging error for iter = %" PRIu8
                                                                               "\n",
                                                                               phyIter);
                                                                        print_str(
                                                                            "GDL: Cannot use SASAddress or MN+SN to "
                                                                            "match drives. Trying final "
                                                                            "possibility: PhyInfo\n");
#    endif // CSMI_DEBUG
                                                                    }
                                                                }
                                                            }
                                                        }
                                                        if (foundDevice)
                                                        {
                                                            M_INITIALIZE_STRUCTURE(d, sizeof(tDevice));
                                                            d->sanity.size    = ver.size;
                                                            d->sanity.version = ver.version;
                                                            d->dFlags         = flags;
#    if defined(CSMI_DEBUG)
                                                            print_str("GDL: Calling get_CSMI_RAID_Device\n");
#    endif // CSMI_DEBUG
                                                            returnValue = get_CSMI_RAID_Device(handle, d);
                                                            if (returnValue != SUCCESS)
                                                            {
#    if defined(CSMI_DEBUG)
                                                                print_str("GDL: Failed to get CSMI RAID device\n");
#    endif // CSMI_DEBUG
                                                                failedGetDeviceCount++;
                                                            }
                                                            ++d;
                                                            // If we were unable to open the device using
                                                            // get_CSMI_Device, then  we need to increment the failure
                                                            // counter. - TJE
                                                            ++found;
                                                        }
                                                        break;
                                                    default:
                                                        break;
                                                    }
                                                }
                                            }
                                        }
                                        safe_free_csmi_raid_config(&csmiRAIDConfig);
                                    }
                                }
                                if (raidInfoIncomplete)
                                {
                                    // So there is not any other method that will work to match devices. So this will
                                    // rely strictly on the PhyInfo. This has a lot of draw backs. There is nothing that
                                    // can be done to ensure we find all drives, we also may end up finding duplicates,
                                    // or even extras. Solving these problems is probably possible by removing
                                    // duplicates at the end, but that is far from optimal -TJE
                                    for (uint8_t phyIter = UINT8_C(0), physFound = UINT8_C(0);
                                         phyIter < UINT8_C(32) && physFound < phyInfo.Information.bNumberOfPhys &&
                                         found < numberOfDevices;
                                         ++phyIter)
                                    {
                                        if (phyInfo.Information.Phy[phyIter].Attached.bDeviceType ==
                                            CSMI_SAS_NO_DEVICE_ATTACHED)
                                        {
                                            // nothing here, so continue
#    if defined(CSMI_DEBUG)
                                            printf("GDL: skipping %" PRIu8
                                                   " as attached data shows no device connected.\n",
                                                   phyIter);
#    endif // CSMI_DEBUG
                                            continue;
                                        }
                                        ++physFound; // increment since we have found a valid phy to check information
                                                     // on.
                                        if (!matchedPhys[phyIter]) // only do this for phys we did not already scan
                                                                   // successfully above-TJE
                                        {
#    if defined(CSMI_DEBUG)
                                            printf("Checking phy error list with phy %" PRIu8 "\n", phyIter);
#    endif // CSMI_DEBUG
           // Each attached device will be considered a "found device" in this case.
                                            DECLARE_ZERO_INIT_ARRAY(char, handle, RAID_HANDLE_STRING_MAX_LEN);
                                            if (0 > snprintf_err_handle(
                                                        handle, RAID_HANDLE_STRING_MAX_LEN,
                                                        "csmi:%" CPRIu8 ":%" CPRIu8 ":%" CPRIu8 ":%" CPRIu8,
                                                        controllerNumber,
                                                        phyInfo.Information.Phy[phyIter].bPortIdentifier,
                                                        phyInfo.Information.Phy[phyIter].Attached.bPhyIdentifier, 0))
                                            {
                                                perror("Error formatting CSMI device handle");
                                                continue;
                                            }
#    if defined(CSMI_DEBUG)
                                            printf("GDL: Phy Info last resort device handle found and set as %s\n",
                                                   handle);
#    endif // CSMI_DEBUG
                                            M_INITIALIZE_STRUCTURE(d, sizeof(tDevice));
                                            d->sanity.size     = ver.size;
                                            d->sanity.version  = ver.version;
                                            d->dFlags          = flags;
                                            d->deviceVerbosity = 4;
#    if defined(CSMI_DEBUG)
                                            print_str("GDL: Calling get_CSMI_RAID_Device\n");
#    endif // CSMI_DEBUG
                                            returnValue = get_CSMI_RAID_Device(handle, d);
                                            if (returnValue != SUCCESS)
                                            {
#    if defined(CSMI_DEBUG)
                                                print_str("GDL: Failed to get CSMI RAID device\n");
#    endif // CSMI_DEBUG
                                                failedGetDeviceCount++;
                                            }
                                            else if (d->drive_info.drive_type == ATAPI_DRIVE ||
                                                     d->drive_info.drive_type == UNKNOWN_DRIVE)
                                            {
                                                // ATAPI drives can show up, but we do not need to scan them with CSMI,
                                                // so check if it is ATAPI or not! ATAPI devices will not be part of a
                                                // RAID, so we do not need to add them in CSMI code. If we want to show
                                                // them in the software, windows can scan \\.\CDROM<id> handles
#    if defined(CSMI_DEBUG)
                                                print_str("GDL: Found ATAPI drive. Skipping.\n");
#    endif // CSMI_DEBUG
           // memset the device because it can still show up and we do not want it to leave anything behind if we are
           // reusing the device structure for a different device.
                                                M_INITIALIZE_STRUCTURE(d, sizeof(tDevice));
                                                continue;
                                            }
                                            ++d;
                                            // If we were unable to open the device using get_CSMI_Device, then  we need
                                            // to increment the failure counter. - TJE
                                            ++found;
                                        }
                                    }
                                }
                            }
                        }
#    if defined(CSMI_DEBUG)
                        print_str("GDL: Updating raid list\n");
#    endif // CSMI_DEBUG
                        bool pointerAtBeginningOfRAIDList = raidList == *beginningOfList ? true : false;
                        raidList                          = remove_RAID_Handle(raidList, previousRaidListEntry);
                        if (pointerAtBeginningOfRAIDList)
                        {
                            // if the first entry in the list was removed, we need up update the pointer before we exit
                            // so that the code that called here won't have an invalid pointer
                            *beginningOfList = raidList;
                        }
                        handleRemoved = true;
#    if !defined(_WIN32) // loop through controller numbers
                    }
#    endif //_WIN32
                }
                // close handle to the controller
#    if defined(_WIN32)
                if (fd != INVALID_HANDLE_VALUE)
                {
                    CloseHandle(fd);
                }
#    else  //_WIN32
                if (fd < 0)
                {
                    close(fd);
                }
#    endif //_WIN32
                if (!handleRemoved)
                {
                    previousRaidListEntry =
                        raidList; // store handle we just looked at in case we need to remove one from the list
                    // increment to next element in the list
                    raidList = raidList->next;
                }
            }
        }
        if (found == failedGetDeviceCount)
        {
#    if defined(CSMI_DEBUG)
            print_str("GDL: Setting failure as no RAID devices could be opened\n");
#    endif // CSMI_DEBUG
            returnValue = FAILURE;
        }
        else if (failedGetDeviceCount)
        {
            returnValue = WARN_NOT_ALL_DEVICES_ENUMERATED;
#    if defined(CSMI_DEBUG)
            print_str("GDL: Setting warning that not all device enumerated properly\n");
#    endif // CSMI_DEBUG
        }
    }

    return returnValue;
}

static eReturnValues send_SSP_Passthrough_Command(ScsiIoCtx* scsiIoCtx)
{
    eReturnValues ret = OS_PASSTHROUGH_FAILURE;
    if (!scsiIoCtx)
    {
        return BAD_PARAMETER;
    }
    csmiSSPIn  sspInputs;
    csmiSSPOut sspOutputs;
    DECLARE_SEATIMER(sspTimer);
    M_INITIALIZE_STRUCTURE(&sspInputs, sizeof(csmiSSPIn));
    M_INITIALIZE_STRUCTURE(&sspOutputs, sizeof(csmiSSPOut));

    sspInputs.cdb            = scsiIoCtx->cdb;
    sspInputs.cdbLength      = scsiIoCtx->cdbLength;
    sspInputs.connectionRate = CSMI_SAS_LINK_RATE_NEGOTIATED;
    sspInputs.dataLength     = scsiIoCtx->dataLength;
    M_IGNORE_SAFE_ERRNO_CALL(
        safe_memcpy(sspInputs.destinationSASAddress, 8, scsiIoCtx->device->os_info.csmiDeviceData->sasAddress, 8),
        "The SAS Address is always 8 bytes so this never fails");
    M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(sspInputs.lun, 8, scsiIoCtx->device->os_info.csmiDeviceData->sasLUN, 8),
                             "The SAS Address is always 8 bytes so this never fails");
    sspInputs.phyIdentifier  = scsiIoCtx->device->os_info.csmiDeviceData->phyIdentifier;
    sspInputs.portIdentifier = scsiIoCtx->device->os_info.csmiDeviceData->portIdentifier;
    sspInputs.ptrData        = scsiIoCtx->pdata;
    sspInputs.timeoutSeconds = scsiIoCtx->timeout;

    sspInputs.flags = CSMI_SAS_SSP_TASK_ATTRIBUTE_SIMPLE; // start with this. don't really care about other attributes
    switch (scsiIoCtx->direction)
    {
    case XFER_DATA_IN:
        sspInputs.flags |= CSMI_SAS_SSP_READ;
        break;
    case XFER_DATA_OUT:
        sspInputs.flags |= CSMI_SAS_SSP_WRITE;
        break;
    case XFER_DATA_IN_OUT:
    case XFER_DATA_OUT_IN:
        sspInputs.flags |= CSMI_SAS_SSP_READ | CSMI_SAS_SSP_WRITE;
        break;
    case XFER_NO_DATA:
    default:
        sspInputs.flags |= CSMI_SAS_SSP_UNSPECIFIED;
        break;
    }

    sspOutputs.sspTimer        = &sspTimer;
    sspOutputs.senseDataLength = scsiIoCtx->senseDataSize;
    sspOutputs.senseDataPtr    = scsiIoCtx->psense;

    // issue the command
    ret = csmi_SSP_Passthrough(scsiIoCtx->device->os_info.csmiDeviceData->csmiDevHandle,
                               scsiIoCtx->device->os_info.csmiDeviceData->controllerNumber, &sspInputs, &sspOutputs,
                               scsiIoCtx->device);

    set_tDevice_Last_Command_Completion_Time_NS(scsiIoCtx->device, get_Nano_Seconds(sspTimer));

    return ret;
}

static eReturnValues send_STP_Passthrough_Command(ScsiIoCtx* scsiIoCtx)
{
    eReturnValues ret = OS_PASSTHROUGH_FAILURE;
    if (!scsiIoCtx || !scsiIoCtx->pAtaCmdOpts)
    {
        return BAD_PARAMETER;
    }
    csmiSTPIn  stpInputs;
    csmiSTPOut stpOutputs;
    sataH2DFis h2dFis;
    DECLARE_ZERO_INIT_ARRAY(uint8_t, statusFIS, 20);
    DECLARE_SEATIMER(stpTimer);
    M_INITIALIZE_STRUCTURE(&stpInputs, sizeof(csmiSTPIn));
    M_INITIALIZE_STRUCTURE(&stpOutputs, sizeof(csmiSTPOut));

    // setup the FIS
    build_H2D_FIS_From_ATA_PT_Command(&h2dFis, &scsiIoCtx->pAtaCmdOpts->tfr,
                                      scsiIoCtx->device->os_info.csmiDeviceData->sataPMPort);
    stpInputs.commandFIS     = &h2dFis;
    stpInputs.dataLength     = scsiIoCtx->pAtaCmdOpts->dataSize;
    stpInputs.ptrData        = scsiIoCtx->pAtaCmdOpts->ptrData;
    stpInputs.connectionRate = CSMI_SAS_LINK_RATE_NEGOTIATED;
    stpInputs.timeoutSeconds = scsiIoCtx->pAtaCmdOpts->timeout;

    // Setup CSMI info to route command to the device.
    M_IGNORE_SAFE_ERRNO_CALL(
        safe_memcpy(stpInputs.destinationSASAddress, 8, scsiIoCtx->device->os_info.csmiDeviceData->sasAddress, 8),
        "The SAS Address is always 8 bytes so this never fails");
    stpInputs.phyIdentifier  = scsiIoCtx->device->os_info.csmiDeviceData->phyIdentifier;
    stpInputs.portIdentifier = scsiIoCtx->device->os_info.csmiDeviceData->portIdentifier;

    // setup command flags
    switch (scsiIoCtx->pAtaCmdOpts->commandDirection)
    {
    case XFER_DATA_IN:
        stpInputs.flags |= CSMI_SAS_STP_READ;
        break;
    case XFER_DATA_OUT:
        stpInputs.flags |= CSMI_SAS_STP_WRITE;
        break;
    case XFER_NO_DATA:
    default:
        stpInputs.flags |= CSMI_SAS_STP_UNSPECIFIED;
        break;
    }

    switch (scsiIoCtx->pAtaCmdOpts->commadProtocol)
    {
    case ATA_PROTOCOL_PIO:
        stpInputs.flags |= CSMI_SAS_STP_PIO;
        break;
    case ATA_PROTOCOL_UDMA:
    case ATA_PROTOCOL_DMA:
        stpInputs.flags |= CSMI_SAS_STP_DMA;
        break;
    case ATA_PROTOCOL_DEV_DIAG:
        stpInputs.flags |= CSMI_SAS_STP_EXECUTE_DIAG; // note: cast is to remove a warning that only shows up on this
                                                      // flag due to its value.
        break;
    case ATA_PROTOCOL_PACKET:
    case ATA_PROTOCOL_PACKET_DMA:
        stpInputs.flags |= CSMI_SAS_STP_PACKET;
        break;
    case ATA_PROTOCOL_DMA_QUE:
    case ATA_PROTOCOL_DMA_FPDMA:
        stpInputs.flags |= CSMI_SAS_STP_DMA_QUEUED;
        break;
    case ATA_PROTOCOL_NO_DATA:
    case ATA_PROTOCOL_DEV_RESET:
    default:
        break;
    }

    // setup some stuff for output results
    stpOutputs.statusFIS    = &statusFIS[0];
    stpOutputs.statusFISLen = 20;
    stpOutputs.stpTimer     = &stpTimer;

    // send the IO
    ret = csmi_STP_Passthrough(scsiIoCtx->device->os_info.csmiDeviceData->csmiDevHandle,
                               scsiIoCtx->device->os_info.csmiDeviceData->controllerNumber, &stpInputs, &stpOutputs,
                               scsiIoCtx->device);

    set_tDevice_Last_Command_Completion_Time_NS(scsiIoCtx->device, get_Nano_Seconds(stpTimer));

    // Check result and copy back additional info.
    if (stpOutputs.retryAsSSPPassthrough)
    {
        // STP is not supported by this controller/driver for this device.
        // So now we need to send the IO as SSP.
        // First, try SAT (no changes), if that fails for invalid operation code, then try legacy CSMI...after that, we
        // are done retrying.
        ret = send_SSP_Passthrough_Command(
            scsiIoCtx); // This is all we should have to do since SAT style CDBs are always created by default.
        // Check the result. If it was a invalid op code, we could have passed
        if (ret == SUCCESS)
        {
            // check the sense data to see if it is an invalid command or not
            // TODO: Check if A1h vs 85h SAT opcodes for retry???
            if (is_Invalid_Opcode(scsiIoCtx->psense, scsiIoCtx->senseDataSize))
            {
                scsiIoCtx->device->drive_info.passThroughHacks.passthroughType =
                    ATA_PASSTHROUGH_CSMI; // change to the legacy passthrough
                ret = ata_Passthrough_Command(scsiIoCtx->device, scsiIoCtx->pAtaCmdOpts);
            }
        }
        else
        {
            // something else is wrong....call it a passthrough failure
            ret = OS_PASSTHROUGH_FAILURE;
        }
    }
    else if (ret == SUCCESS)
    {
        // check the status FIS, and set up the proper response
        // This FIS should be either D2H or possibly PIO Setup
        ptrSataD2HFis      d2h    = C_CAST(ptrSataD2HFis, &statusFIS[0]);
        ptrSataPIOSetupFis pioSet = C_CAST(ptrSataPIOSetupFis, &statusFIS[0]);
        ataReturnTFRs rtfrs; // create this temporarily to save fis output results, then we'll pack it into sense data
        M_INITIALIZE_STRUCTURE(&rtfrs, sizeof(ataReturnTFRs));
        switch (statusFIS[0])
        {
        case FIS_TYPE_REG_D2H:
            rtfrs.status    = d2h->status;
            rtfrs.error     = d2h->error;
            rtfrs.device    = d2h->device;
            rtfrs.lbaLow    = d2h->lbaLow;
            rtfrs.lbaMid    = d2h->lbaMid;
            rtfrs.lbaHi     = d2h->lbaHi;
            rtfrs.lbaLowExt = d2h->lbaLowExt;
            rtfrs.lbaMidExt = d2h->lbaMidExt;
            rtfrs.lbaHiExt  = d2h->lbaHiExt;
            rtfrs.secCnt    = d2h->sectorCount;
            rtfrs.secCntExt = d2h->sectorCountExt;
            break;
        case FIS_TYPE_PIO_SETUP:
            rtfrs.status    = pioSet->eStatus;
            rtfrs.error     = pioSet->error;
            rtfrs.device    = pioSet->device;
            rtfrs.lbaLow    = pioSet->lbaLow;
            rtfrs.lbaMid    = pioSet->lbaMid;
            rtfrs.lbaHi     = pioSet->lbaHi;
            rtfrs.lbaLowExt = pioSet->lbaLowExt;
            rtfrs.lbaMidExt = pioSet->lbaMidExt;
            rtfrs.lbaHiExt  = pioSet->lbaHiExt;
            rtfrs.secCnt    = pioSet->sectorCount;
            rtfrs.secCntExt = pioSet->sectorCountExt;
            break;
        default:
            // Unknown FIS response type
            ret = UNKNOWN;
            break;
        }
        // dummy up sense data since that is what the above layers look for. Use descriptor format.
        if (scsiIoCtx->psense) // check that the pointer is valid
        {
            if (scsiIoCtx->senseDataSize >=
                22) // check that the sense data buffer is big enough to fill in our rtfrs using descriptor format
            {
                scsiIoCtx->returnStatus.format   = SCSI_SENSE_CUR_INFO_DESC;
                scsiIoCtx->returnStatus.senseKey = 0x01; // check condition
                // setting ASC/ASCQ to ATA Passthrough Information Available
                scsiIoCtx->returnStatus.asc  = 0x00;
                scsiIoCtx->returnStatus.ascq = 0x1D;
                // now fill in the sens buffer
                scsiIoCtx->psense[0] = SCSI_SENSE_CUR_INFO_DESC;
                scsiIoCtx->psense[1] = 0x01; // recovered error
                // setting ASC/ASCQ to ATA Passthrough Information Available
                scsiIoCtx->psense[2]  = 0x00; // ASC
                scsiIoCtx->psense[3]  = 0x1D; // ASCQ
                scsiIoCtx->psense[4]  = 0;
                scsiIoCtx->psense[5]  = 0;
                scsiIoCtx->psense[6]  = 0;
                scsiIoCtx->psense[7]  = 0x0E; // additional sense length
                scsiIoCtx->psense[8]  = 0x09; // descriptor code
                scsiIoCtx->psense[9]  = 0x0C; // additional descriptor length
                scsiIoCtx->psense[10] = 0;
                if (scsiIoCtx->pAtaCmdOpts->commandType == ATA_CMD_TYPE_EXTENDED_TASKFILE)
                {
                    scsiIoCtx->psense[10] |= 0x01; // set the extend bit
                    // fill in the ext registers while we're in this if...no need for another one
                    scsiIoCtx->psense[12] = rtfrs.secCntExt; // Sector Count Ext
                    scsiIoCtx->psense[14] = rtfrs.lbaLowExt; // LBA Lo Ext
                    scsiIoCtx->psense[16] = rtfrs.lbaMidExt; // LBA Mid Ext
                    scsiIoCtx->psense[18] = rtfrs.lbaHiExt;  // LBA Hi
                }
                // fill in the returned 28bit registers
                scsiIoCtx->psense[11] = rtfrs.error;  // Error
                scsiIoCtx->psense[13] = rtfrs.secCnt; // Sector Count
                scsiIoCtx->psense[15] = rtfrs.lbaLow; // LBA Lo
                scsiIoCtx->psense[17] = rtfrs.lbaMid; // LBA Mid
                scsiIoCtx->psense[19] = rtfrs.lbaHi;  // LBA Hi
                scsiIoCtx->psense[20] = rtfrs.device; // Device/Head
                scsiIoCtx->psense[21] = rtfrs.status; // Status
            }
        }
    }

    return ret;
}

M_PARAM_RW(1) OPENSEA_TRANSPORT_API eReturnValues send_CSMI_IO(ScsiIoCtx* M_NONNULL scsiIoCtx)
{
    eReturnValues ret = OS_PASSTHROUGH_FAILURE;
    if (scsiIoCtx->pAtaCmdOpts && (scsiIoCtx->device->os_info.csmiDeviceData->portProtocol & CSMI_SAS_PROTOCOL_SATA ||
                                   scsiIoCtx->device->os_info.csmiDeviceData->portProtocol & CSMI_SAS_PROTOCOL_STP))
    {
        ret = send_STP_Passthrough_Command(scsiIoCtx);
    }
    else if (scsiIoCtx->device->os_info.csmiDeviceData->portProtocol & CSMI_SAS_PROTOCOL_SSP)
    {
        ret = send_SSP_Passthrough_Command(scsiIoCtx);
    }
    // Need case to translate SCSI CDB to ATA command!
    else if (get_Device_DriveType(scsiIoCtx->device) == ATA_DRIVE)
    {
        // Software SAT translation
        ret = translate_SCSI_Command(scsiIoCtx->device, scsiIoCtx);
    }
    else
    {
        return BAD_PARAMETER;
    }
    return ret;
}

OPENSEA_TRANSPORT_API void print_CSMI_Device_Info(const tDevice* M_NONNULL device)
{
    if (device->os_info.csmiDeviceData && device->os_info.csmiDeviceData->csmiDeviceInfoValid)
    {
        // print the things we stored since those are what we currently care about. Can add printing other things out
        // later if they are determined to be of use. - TJE
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n=====CSMI Info=====\n");
        print_tDevice_Verbose_Formatted_String(
            device, VERBOSITY_COMMAND_VERBOSE, "\tCSMI Version: %" CPRIu16 ".%" CPRIu16 "\n",
            device->os_info.csmiDeviceData->csmiMajorVersion, device->os_info.csmiDeviceData->csmiMinorVersion);
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tSecurity Access: ");
        switch (device->os_info.csmiDeviceData->securityAccess)
        {
        case CSMI_SECURITY_ACCESS_NONE:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "None\n");
            break;
        case CSMI_SECURITY_ACCESS_RESTRICTED:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Restricted\n");
            break;
        case CSMI_SECURITY_ACCESS_LIMITED:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Limited\n");
            break;
        case CSMI_SECURITY_ACCESS_FULL:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Full\n");
            break;
        }
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tCSMI Known driver type: ");
        switch (device->os_info.csmiDeviceData->csmiKnownDriverType)
        {
        case CSMI_DRIVER_UNKNOWN:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Unknown\n");
            break;
        case CSMI_DRIVER_INTEL_RAPID_STORAGE_TECHNOLOGY:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Intel Rapid Storage Technology\n");
            break;
        case CSMI_DRIVER_INTEL_VROC:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Intel VROC\n");
            break;
        case CSMI_DRIVER_AMD_RCRAID:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "AMD RCRAID\n");
            break;
        case CSMI_DRIVER_HPCISS:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "HPCISS\n");
            break;
        case CSMI_DRIVER_ARCSAS:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "ARCSAS\n");
            break;
        case CSMI_DRIVER_INTEL_RAPID_STORAGE_TECHNOLOGY_VD:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Intel RST VD\n");
            break;
        case CSMI_DRIVER_INTEL_GENERIC:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Generic Intel\n");
            break;
        case CSMI_DRIVER_HPSAMD:
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "HP SAMD\n");
            break;
        }
        if (device->os_info.csmiDeviceData->intelRSTSupport.intelRSTSupported &&
            device->os_info.csmiDeviceData->intelRSTSupport.nvmePassthrough)
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tIntel RST NVMe device.\n");
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tPath ID  : %" CPRIu8 "\n",
                                                   device->os_info.csmiDeviceData->scsiAddress.pathId);
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tTarget ID: %" CPRIu8 "\n",
                                                   device->os_info.csmiDeviceData->scsiAddress.targetId);
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tLUN      : %" CPRIu8 "\n",
                                                   device->os_info.csmiDeviceData->scsiAddress.lun);
        }
        else
        {
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tPHY ID: %" CPRIX8 "h\n",
                                                   device->os_info.csmiDeviceData->phyIdentifier);
            print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "\tPort ID: %" CPRIX8 "h\n",
                                                   device->os_info.csmiDeviceData->portIdentifier);
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tSupported Port Protocols:\n");
            if (device->os_info.csmiDeviceData->portProtocol & CSMI_SAS_PROTOCOL_SATA)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSATA\n");
            }
            if (device->os_info.csmiDeviceData->portProtocol & CSMI_SAS_PROTOCOL_SMP)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSMP\n");
            }
            if (device->os_info.csmiDeviceData->portProtocol & CSMI_SAS_PROTOCOL_STP)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSTP\n");
            }
            if (device->os_info.csmiDeviceData->portProtocol & CSMI_SAS_PROTOCOL_SSP)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\t\tSSP\n");
            }

            print_tDevice_Verbose_Formatted_String(
                device, VERBOSITY_COMMAND_VERBOSE,
                "\tSAS Address: %02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8
                "%02" CPRIX8 "%02" CPRIX8 "h\n",
                device->os_info.csmiDeviceData->sasAddress[0], device->os_info.csmiDeviceData->sasAddress[1],
                device->os_info.csmiDeviceData->sasAddress[2], device->os_info.csmiDeviceData->sasAddress[3],
                device->os_info.csmiDeviceData->sasAddress[4], device->os_info.csmiDeviceData->sasAddress[5],
                device->os_info.csmiDeviceData->sasAddress[6], device->os_info.csmiDeviceData->sasAddress[7]);
            print_tDevice_Verbose_Formatted_String(
                device, VERBOSITY_COMMAND_VERBOSE,
                "\tSAS Lun: %02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8 "%02" CPRIX8
                "%02" CPRIX8 "h\n",
                device->os_info.csmiDeviceData->sasLUN[0], device->os_info.csmiDeviceData->sasLUN[1],
                device->os_info.csmiDeviceData->sasLUN[2], device->os_info.csmiDeviceData->sasLUN[3],
                device->os_info.csmiDeviceData->sasLUN[4], device->os_info.csmiDeviceData->sasLUN[5],
                device->os_info.csmiDeviceData->sasLUN[6], device->os_info.csmiDeviceData->sasLUN[7]);
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tSCSI Address: ");
            if (device->os_info.csmiDeviceData->scsiAddressValid)
            {
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                       "\t\tHost Index: %" CPRIu8 "\n",
                                                       device->os_info.csmiDeviceData->scsiAddress.hostIndex);
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                       "\t\tPath ID  : %" CPRIu8 "\n",
                                                       device->os_info.csmiDeviceData->scsiAddress.pathId);
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                       "\t\tTarget ID: %" CPRIu8 "\n",
                                                       device->os_info.csmiDeviceData->scsiAddress.targetId);
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE,
                                                       "\t\tLUN      : %" CPRIu8 "\n",
                                                       device->os_info.csmiDeviceData->scsiAddress.lun);
            }
            else
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "Not Valid\n");
            }
            if (device->os_info.csmiDeviceData->signatureFISValid)
            {
                print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\tSATA Signature FIS:\n");
                print_tDevice_Verbose_FIS(device, VERBOSITY_COMMAND_VERBOSE,
                                          &device->os_info.csmiDeviceData->signatureFIS, H2D_FIS_LENGTH);
            }
        }
    }
    else
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                     "No CSMI info, not a CSMI supporting device.\n");
    }
}

#endif // ENABLE_CSMI
