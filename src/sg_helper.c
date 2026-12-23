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

// If _GNU_SOURCE is not already defined, define it to get access to versionsort
// NOTE: This will be undefined at the end of this file if GNU_SOURCE_DEFINED_IN_SG_HELPER is set to prevent unexpected
//       behavior in any other parts of the code.
// NOTE: Adding this definition like this so that it can also easily be removed as necessary in the future in case of
// errors.
#if !defined(_GNU_SOURCE)
#    define _GNU_SOURCE // NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp)
#    define GNU_SOURCE_DEFINED_IN_SG_HELPER
#    if defined(_DEBUG)
#        pragma message "Defining _GNU_SOURCE since it was not already defined."
#    endif //_DEBUG
#endif     //! defined (_GNU_SOURCE)

#include "bit_manip.h"
#include "code_attributes.h"
#include "common_types.h"
#include "error_translation.h"
#include "io_utils.h"
#include "math_utils.h"
#include "memory_safety.h"
#include "precision_timer.h"
#include "sleep.h"
#include "sort_and_search.h"
#include "string_utils.h"
#include "time_utils.h"
#include "type_conversion.h"
#include "warning_ctl.h"

#include "adapter_info.h"
#include "ata_helper_func.h"
#include "cmds.h"
#include "nix_mounts.h"
#include "nvme_helper_func.h"
#include "posix_common_lowlevel.h"
#include "scsi_helper_func.h"
#include "sg_helper.h"
#include "sntl_helper.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <libgen.h> //for basename and dirname
#include <mntent.h>
#include <scsi/scsi.h>
#include <scsi/sg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/file.h> //flock
#include <sys/ioctl.h>
#include <sys/mman.h>  //for mmap pci reads. Potential to move.
#include <sys/mount.h> //for umount and umount2. NOTE: This defines the things we need from linux/fs.h as well, which is why that is commented out - TJE
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h> // for close

// This must be included AFTER sys/mount.h
#include <linux/fs.h> //for BLKRRPART to refresh partition info after completion of an erase

#if defined(__has_include) // GCC5 and higher support this, BUT only if a C standard is specified. The -std=gnuXX does
                           // not support this properly for some odd reason.
#    if __has_include(<linux/nvme_ioctl.h>)
#        if defined(_DEBUG)
#            pragma message "Using linux/nvme_ioctl.h"
#        endif
#        include <linux/nvme_ioctl.h>
#        if !defined(SEA_NVME_IOCTL_H)
#            define SEA_NVME_IOCTL_H
#        endif
#    elif __has_include(<linux/nvme.h>)
#        if defined(_DEBUG)
#            pragma message "Using linux/nvme.h"
#        endif
#        include <linux/nvme.h>
#        if !defined(SEA_NVME_IOCTL_H)
#            define SEA_NVME_IOCTL_H
#        endif
#    elif __has_include(<uapi/nvme.h>)
#        if defined(_DEBUG)
#            pragma message "Using uapi/nvme.h"
#        endif
#        include <uapi/nvme.h>
#        if !defined(SEA_UAPI_NVME_H)
#            define SEA_UAPI_NVME_H
#        endif
#    else //__has_include could not locate the header, check if it was specified by the user through a define.
#        if defined(SEA_NVME_IOCTL_H)
#            include <linux/nvme_ioctl.h>
#        elif defined(SEA_NVME_H)
#            include <linux/nvme.h>
#        elif defined(SEA_UAPI_NVME_H)
#            include <uapi/nvme.h>
#        else
#            pragma message "No NVMe header detected with __has_include. Assuming no NVMe support."
#        endif
#    endif
#    if __has_include(<linux/bsg.h>)
#        if defined(_DEBUG)
#            pragma message "Using linux/bsg.h"
#        endif
#        include <linux/bsg.h>
#        if !defined(SEA_BSG_IOCTL_H)
#            define SEA_BSG_IOCTL_H
#        endif
#    else
#        include "sg_io_v4.h" // Always include our sg_io_v4.h for consistent struct definition (cross-compilation compatible)
#        if !defined(SEA_BSG_IOCTL_H)
#            define SEA_BSG_IOCTL_H
#        endif
#    endif
#else
#    if defined(SEA_NVME_IOCTL_H)
#        include <linux/nvme_ioctl.h>
#    elif defined(SEA_NVME_H)
#        include <linux/nvme.h>
#    elif defined(SEA_UAPI_NVME_H)
#        include <uapi/nvme.h>
#    else
#        pragma message                                                                                                \
            "No NVMe header detected. Assuming no NVMe support. Define one of the following to include the correct NVMe header: SEA_NVME_IOCTL_H, SEA_NVME_H, or SEA_UAPI_NVME_H\nThese specify whether the NVMe IOCTL is in /usr/include/linux/nvme_ioctl.h, /usr/include/linux/nvme.h, or /usr/include/uapi/nvme.h"
#    endif
#    if defined(SEA_BSG_IOCTL_H)
#        include <linux/bsg.h>
#    else
#        include "sg_io_v4.h" // Always include our sg_io_v4.h for consistent struct definition (cross-compilation compatible)
#        if !defined(SEA_BSG_IOCTL_H)
#            define SEA_BSG_IOCTL_H
#        endif
#    endif
#endif

#if defined(ENABLE_CISS)
#    include "ciss_helper_func.h"
#    include "raid_scan_helper.h"
#endif // ENABLE_CISS

// If this returns true, a timeout can be sent with INFINITE_TIMEOUT_VALUE definition and it will be issued, otherwise
// you must try MAX_CMD_TIMEOUT_SECONDS instead
OPENSEA_TRANSPORT_API bool os_Is_Infinite_Timeout_Supported(void)
{
    return true;
}

extern bool validate_Device_Struct(versionBlock);

static eReturnValues linux_Discovery_Error(int error)
{
    if (error == ENOMEM)
    {
        return MEMORY_FAILURE;
    }
    if (error == EACCES || error == EPERM)
    {
        return PERMISSION_DENIED;
    }
    if (error == ENOENT || error == ENODEV || error == ENXIO)
    {
        return DEVICE_INVALID;
    }
    return error == EBUSY ? DEVICE_BUSY : FAILURE;
}

// Local helper functions for debugging
#if defined(_DEBUG)
static void print_io_hdr(sg_io_hdr_t* pIo)
{
    DECLARE_ZERO_INIT_ARRAY(char, timeFormat, TIME_STRING_LENGTH);
    time_t time_now = time(M_NULLPTR);
    printf("\n%s: %s---------------------------------\n", __FUNCTION__,
           get_Current_Time_String(&time_now, timeFormat, TIME_STRING_LENGTH));
    printf("type int interface_id %d\n", pIo->interface_id);                    /* [i] 'S' (required) */
    printf("type int  dxfer_direction %d\n", pIo->dxfer_direction);             /* [i] */
    printf("type unsigned char cmd_len 0x%x\n", pIo->cmd_len);                  /* [i] */
    printf("type unsigned char mx_sb_len 0x%x\n", pIo->mx_sb_len);              /* [i] */
    printf("type unsigned short iovec_count 0x%x\n", pIo->iovec_count);         /* [i] */
    printf("type unsigned int dxfer_len %d\n", pIo->dxfer_len);                 /* [i] */
    printf("type void * dxferp %p\n", C_CAST(unsigned int*, pIo->dxferp));      /* [i], [*io] */
    printf("type unsigned char * cmdp %p\n", C_CAST(unsigned int*, pIo->cmdp)); /* [i], [*i]  */
    printf("type unsigned char * sbp %p\n", C_CAST(unsigned int*, pIo->sbp));   /* [i], [*o]  */
    printf("type unsigned int timeout %d\n", pIo->timeout);                     /* [i] unit: millisecs */
    printf("type unsigned int flags 0x%x\n", pIo->flags);                       /* [i] */
    printf("type int pack_id %d\n", pIo->pack_id);                              /* [i->o] */
    printf("type void * usr_ptr %p\n", C_CAST(unsigned int*, pIo->usr_ptr));    /* [i->o] */
    printf("type unsigned char status 0x%x\n", pIo->status);                    /* [o] */
    printf("type unsigned char maskedStatus 0x%x\n", pIo->masked_status);       /* [o] */
    printf("type unsigned char msg_status 0x%x\n", pIo->msg_status);            /* [o] */
    printf("type unsigned char sb_len_wr 0x%x\n", pIo->sb_len_wr);              /* [o] */
    printf("type unsigned short host_status 0x%x\n", pIo->host_status);         /* [o] */
    printf("type unsigned short driver_status 0x%x\n", pIo->driver_status);     /* [o] */
    printf("type int resid %d\n", pIo->resid);                                  /* [o] */
    printf("type unsigned int duration %d\n", pIo->duration);                   /* [o] */
    printf("type unsigned int info 0x%x\n", pIo->info);                         /* [o] */
    print_str("-----------------------------------------\n");
}
#endif //_DEBUG

static int sg_filter(const struct dirent* entry)
{
    return !strncmp("sg", entry->d_name, 2);
}

// get sd devices, but ignore any partition number information since that isn't something we can actually send commands
// to
static int sd_filter(const struct dirent* entry)
{
    int sdHandle = strncmp("sd", entry->d_name, 2);
    if (sdHandle != 0)
    {
        return !sdHandle;
    }
    const char* partition = strpbrk(entry->d_name, "0123456789");
    if (partition != M_NULLPTR)
    {
        return sdHandle;
    }
    else
    {
        return !sdHandle;
    }
}

// This function is not currently used or tested...if we need to make more changes for pre-2.6 kernels, we may need
// this. bool does_Kernel_Support_SysFS_Link_Mapping()
//{
//     bool linkMappingSupported = false;
//     //kernel version 2.6 and higher is required to map the handles between sg and sd/sr/st/scd
//     OSVersionNumber linuxVersion;
//     safe_memset(&linuxVersion, sizeof(OSVersionNumber), 0, sizeof(OSVersionNumber));
//     if(SUCCESS == get_Operating_System_Version_And_Name(&linuxVersion, M_NULLPTR))
//     {
//         if (linuxVersion.versionType.linuxVersion.kernelVersion >= 2 &&
//         linuxVersion.versionType.linuxVersion.majorVersion >= 6)
//         {
//             linkMappingSupported = true;
//         }
//     }
//     return linkMappingSupported;
// }

static bool is_Block_Device_Handle(const char* handle)
{
    bool isBlockDevice = false;
    if (handle && safe_strlen(handle))
    {
        if (strstr(handle, "sd") || strstr(handle, "st") || strstr(handle, "sr") || strstr(handle, "scd"))
        {
            isBlockDevice = true;
        }
    }
    return isBlockDevice;
}

static bool is_SCSI_Generic_Handle(const char* handle)
{
    bool isGenericDevice = false;
    if (handle && safe_strlen(handle))
    {
        if (strstr(handle, "sg") && !strstr(handle, "bsg"))
        {
            isGenericDevice = true;
        }
    }
    return isGenericDevice;
}

static bool is_Block_SCSI_Generic_Handle(const char* handle)
{
    bool isBlockGenericDevice = false;
    if (handle && safe_strlen(handle))
    {
        if (strstr(handle, "bsg"))
        {
            isBlockGenericDevice = true;
        }
    }
    return isBlockGenericDevice;
}

static bool is_NVMe_Handle(const char* handle)
{
    bool isNvmeDevice = false;
    if (handle && safe_strlen(handle))
    {
        if (strstr(handle, "nvme"))
        {
            isNvmeDevice = true;
        }
    }
    return isNvmeDevice;
}

typedef struct s_sysFSLowLevelDeviceInfo
{
    eSCSIPeripheralDeviceType scsiDevType; // in Linux this will be reading the "type" file to get this. If it is not
                                           // available, will retry with "inquiry" data file's first byte
    eDriveType                drive_type;
    eInterfaceType            interface_type;
    adapterInfo               adapter_info;
    driverInfo                driver_info;
    struct
    {
        uint8_t host;    // AKA SCSI adapter #
        uint8_t channel; // AKA bus
        uint8_t target;  // AKA id number
        uint8_t lun;     // logical unit number
    } scsiAddress;
    bool     scsiAddressValid;
    char     fullDevicePath[OPENSEA_PATH_MAX];
    char     primaryHandleStr[OS_HANDLE_NAME_MAX_LENGTH];      // dev/sg or /dev/nvmexny (namespace handle)
    char     secondaryHandleStr[OS_SECOND_HANDLE_NAME_LENGTH]; // dev/sd or /dev/nvmex (controller handle)
    char     tertiaryHandleStr[OS_THIRD_HANDLE_NAME_LENGTH];   // dev/bsg or /dev/ngXnY (nvme generic handle)
    uint16_t queueDepth;                                       // if 0, then this was unable to be read and populated
} sysFSLowLevelDeviceInfo;

#if defined(_DEBUG)
static void print_sysFSLowLevelDeviceInfo(sysFSLowLevelDeviceInfo* sysFsInfo)
{
    printf("Full Device Path: %s\n", sysFsInfo->fullDevicePath);
    printf("Primary Handle: %s\n", sysFsInfo->primaryHandleStr);
    printf("Secondary Handle: %s\n", sysFsInfo->secondaryHandleStr);
    printf("Tertiary Handle: %s\n", sysFsInfo->tertiaryHandleStr);
    printf("SCSI Address: Host %u, Channel %u, Target %u, LUN %u\n", sysFsInfo->scsiAddress.host,
           sysFsInfo->scsiAddress.channel, sysFsInfo->scsiAddress.target, sysFsInfo->scsiAddress.lun);
    printf("Drive Type: %d\n", sysFsInfo->drive_type);
    printf("Interface Type: %d\n", sysFsInfo->interface_type);
    printf("SCSI Device Type: %d\n", sysFsInfo->scsiDevType);
    printf("Adapter Info: Vendor ID 0x%X, Product ID 0x%X, Revision 0x%X, Specifier ID 0x%X\n",
           sysFsInfo->adapter_info.vendorID, sysFsInfo->adapter_info.productID, sysFsInfo->adapter_info.revision,
           sysFsInfo->adapter_info.specifierID);
    printf("Driver Info: Name %s, Version String %s, Major Valid %d, Minor Valid %d, Revision Valid %d, Build "
           "Valid %d, Major Version %u, Minor Version %u, Revision %u, Build Number %u\n",
           sysFsInfo->driver_info.driverName, sysFsInfo->driver_info.driverVersionString,
           C_CAST(int, sysFsInfo->driver_info.majorVerValid), C_CAST(int, sysFsInfo->driver_info.minorVerValid),
           C_CAST(int, sysFsInfo->driver_info.revisionVerValid), C_CAST(int, sysFsInfo->driver_info.buildVerValid),
           sysFsInfo->driver_info.driverMajorVersion, sysFsInfo->driver_info.driverMinorVersion,
           sysFsInfo->driver_info.driverRevision, sysFsInfo->driver_info.driverBuildNumber);
    printf("Queue Depth: %u\n", sysFsInfo->queueDepth);
}
#endif //_DEBUG

#define DRIVER_VERSION_LIST_LENGTH 4

// TODO: It may be better to switch to safe_strtok to parse this...would be much simpler overall
M_NODISCARD static bool get_Driver_Version_Info_From_String(const char* driververstr,
                                                            uint32_t*   versionlist,
                                                            uint8_t     versionlistlen,
                                                            uint8_t*    versionCount)
{
    // There are a few formats that I have seen for this data:
    // major.minor
    // major.minor.rev
    // major.minor.rev[build]-string
    // There may be more.
    if (driververstr && versionlist && versionlistlen == DRIVER_VERSION_LIST_LENGTH &&
        versionCount) // require 4 spaces for the current parsing based off of what is commented above
    {
        char*         end   = M_NULLPTR;
        const char*   str   = driververstr;
        unsigned long value = 0UL;
        *versionCount       = 0;
        // major
        if (0 != safe_strtoul(&value, str, &end, BASE_10_DECIMAL) || end[0] != '.')
        {
            return false;
        }
        versionlist[0] = C_CAST(uint32_t, value);
        *versionCount += 1;
        str = end + 1; // update to past the first dot.
        // minor
        if (0 != safe_strtoul(&value, str, &end, BASE_10_DECIMAL))
        {
            return false;
        }
        versionlist[1] = C_CAST(uint32_t, value);
        *versionCount += 1;
        if (end[0] == '\0')
        {
            return true;
        }
        else if (end[0] == '.' && safe_strlen(end) > SIZE_T_C(1))
        {
            // rev is available
            str = end + 1;
            if (0 != safe_strtoul(&value, str, &end, BASE_10_DECIMAL))
            {
                return false;
            }
            versionlist[2] = C_CAST(uint32_t, value);
            *versionCount += 1;
            if (end[0] == '\0')
            {
                return true;
            }
            else if (end[0] == '[' && safe_strlen(end) > SIZE_T_C(1))
            {
                // build is available
                str = end + 1;
                if (0 != safe_strtoul(&value, str, &end, BASE_10_DECIMAL))
                {
                    return false;
                }
                versionlist[3] = C_CAST(uint32_t, value);
                *versionCount += 1;
                if (end[0] == '\0' || end[0] == ']')
                {
                    // considering this complete for now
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

static M_INLINE void close_sysfs_file(FILE** file)
{
    M_STATIC_CAST(void, fclose(*file));
    *file = M_NULLPTR;
}

static void trim_ctrl_from_line(char* line, rsize_t linelen)
{
    if (linelen == RSIZE_T_C(0) || line == M_NULLPTR)
    {
        return;
    }
    for (rsize_t offset = RSIZE_T_C(0); offset < linelen; offset++)
    {
        if (safe_iscntrl(line[offset]))
        {
            line[offset] = 0;
        }
    }
}

static void get_Driver_Version_Info_From_Path(const char* driverPath, sysFSLowLevelDeviceInfo* sysFsInfo)
{
    // driverPath now has the full path with the name of the driver.
    // the version number can be found in driverPath/module/version if this file exists.
    // Read this file and save the version information
    char* driverVersionFilePath = M_REINTERPRET_CAST(char*, safe_calloc(OPENSEA_PATH_MAX, sizeof(char)));
    if (driverVersionFilePath)
    {
        if (snprintf_err_handle(driverVersionFilePath, OPENSEA_PATH_MAX, "%s/module/version", driverPath) < 0)
        {
            perror("Failure creating driver version file path in get_Driver_Version_Info_From_Path");
            safe_free(&driverVersionFilePath);
            return;
        }
        // printf("driver version file path = %s\n", driverVersionFilePath);
        // convert relative path to a full path. Basically replace ../'s with /sys/ since this will always be ../../bus
        // and we need /sys/buf
        char*  busPtr    = strstr(driverVersionFilePath, "/bus");
        size_t busPtrLen = safe_strlen(busPtr);
        // magic number 4 is for the length of the string "/sys" which is what is being set in the beginning of the
        // path. This is a bit of a mess, but a simple call to realpath was not working, likely due to the current
        // directory not being exactly what we want to start with to allow that function to correctly figure out the
        // path.
        if (0 != safe_memmove(&driverVersionFilePath[4], OPENSEA_PATH_MAX - 4, busPtr, busPtrLen))
        {
            perror("Failure adjusting driver version file path in get_Driver_Version_Info_From_Path");
            safe_free(&driverVersionFilePath);
            return;
        }
        explicit_zeroes(&driverVersionFilePath[busPtrLen + 4], OPENSEA_PATH_MAX - (busPtrLen + 4));
        driverVersionFilePath[0] = '/';
        driverVersionFilePath[1] = 's';
        driverVersionFilePath[2] = 'y';
        driverVersionFilePath[3] = 's';

        FILE*   versionFile = M_NULLPTR;
        errno_t fileopenerr = safe_fopen(&versionFile, driverVersionFilePath, "r");
        if (fileopenerr == 0 && versionFile != M_NULLPTR)
        {
            char*   versionFileData  = M_NULLPTR;
            rsize_t versionFileAlloc = RSIZE_T_C(0);
            rsize_t versionFileSize  = RSIZE_T_C(0);
            if (0 == safe_getline(&versionFileData, &versionFileAlloc, &versionFileSize, versionFile))
            {
                trim_ctrl_from_line(versionFileData, versionFileSize);
                if (0 != safe_strcpy(sysFsInfo->driver_info.driverVersionString, MAX_DRIVER_VER_STR, versionFileData))
                {
                    perror("Failure copying driver version string in get_Driver_Version_Info_From_Path");
                    safe_free(&versionFileData);
                    close_sysfs_file(&versionFile);
                    safe_free(&driverVersionFilePath);
                    return;
                }
                DECLARE_ZERO_INIT_ARRAY(uint32_t, versionList, DRIVER_VERSION_LIST_LENGTH);
                uint8_t versionCount = UINT8_C(0);
                if (get_Driver_Version_Info_From_String(versionFileData, versionList, DRIVER_VERSION_LIST_LENGTH,
                                                        &versionCount))
                {
                    switch (versionCount)
                    {
                    case 4:
                        // try figuring out what is in the extraVerInfo string
                        sysFsInfo->driver_info.majorVerValid      = true;
                        sysFsInfo->driver_info.minorVerValid      = true;
                        sysFsInfo->driver_info.revisionVerValid   = true;
                        sysFsInfo->driver_info.buildVerValid      = true;
                        sysFsInfo->driver_info.driverMajorVersion = versionList[0];
                        sysFsInfo->driver_info.driverMinorVersion = versionList[1];
                        sysFsInfo->driver_info.driverRevision     = versionList[2];
                        sysFsInfo->driver_info.driverBuildNumber  = versionList[3];
                        break;
                    case 3:
                        sysFsInfo->driver_info.majorVerValid      = true;
                        sysFsInfo->driver_info.minorVerValid      = true;
                        sysFsInfo->driver_info.revisionVerValid   = true;
                        sysFsInfo->driver_info.driverMajorVersion = versionList[0];
                        sysFsInfo->driver_info.driverMinorVersion = versionList[1];
                        sysFsInfo->driver_info.driverRevision     = versionList[2];
                        break;
                    case 2:
                        sysFsInfo->driver_info.majorVerValid      = true;
                        sysFsInfo->driver_info.minorVerValid      = true;
                        sysFsInfo->driver_info.driverMajorVersion = versionList[0];
                        sysFsInfo->driver_info.driverMinorVersion = versionList[1];
                        break;
                    default:
                        // error reading the string! consider the whole scanf a failure!
                        // Will need to add other format parsing here if there is something else to read
                        // instead.-TJE
                        sysFsInfo->driver_info.driverMajorVersion = UINT32_C(0);
                        sysFsInfo->driver_info.driverMinorVersion = UINT32_C(0);
                        sysFsInfo->driver_info.driverRevision     = UINT32_C(0);
                        sysFsInfo->driver_info.driverBuildNumber  = UINT32_C(0);
                        break;
                    }
                }
                else
                {
                    sysFsInfo->driver_info.driverMajorVersion = UINT32_C(0);
                    sysFsInfo->driver_info.driverMinorVersion = UINT32_C(0);
                    sysFsInfo->driver_info.driverRevision     = UINT32_C(0);
                    sysFsInfo->driver_info.driverBuildNumber  = UINT32_C(0);
                }
            }
            safe_free(&versionFileData);
            close_sysfs_file(&versionFile);
        }
        char* drvPathDup = M_NULLPTR;
        if (safe_strdup(&drvPathDup, driverPath) == 0 && drvPathDup != M_NULLPTR)
        {
            if (0 != safe_strcpy(sysFsInfo->driver_info.driverName, MAX_DRIVER_NAME, basename(drvPathDup)))
            {
                perror("Error copying driver name when reading driver information from sysfs (likely truncation)");
            }
            safe_free(&drvPathDup);
        }
        safe_free(&driverVersionFilePath);
    }
}

static bool read_sysfs_file_uint8(FILE* sysfsfile, uint8_t* value)
{
    bool success = false;
    if (sysfsfile != M_NULLPTR && value != M_NULLPTR)
    {
        char*   line      = M_NULLPTR;
        rsize_t linealloc = RSIZE_T_C(0);
        rsize_t linelen   = RSIZE_T_C(0);
        if (0 == safe_getline(&line, &linealloc, &linelen, sysfsfile) && linelen > RSIZE_T_C(0))
        {
            trim_ctrl_from_line(line, linelen);
            success = get_And_Validate_Integer_Input_Uint8(line, M_NULLPTR, ALLOW_UNIT_NONE, value);
        }
        safe_free(&line);
    }
    return success;
}

static bool read_sysfs_file_uint16(FILE* sysfsfile, uint16_t* value)
{
    bool success = false;
    if (sysfsfile != M_NULLPTR && value != M_NULLPTR)
    {
        char*   line      = M_NULLPTR;
        rsize_t linealloc = RSIZE_T_C(0);
        rsize_t linelen   = RSIZE_T_C(0);
        if (0 == safe_getline(&line, &linealloc, &linelen, sysfsfile) && linelen > RSIZE_T_C(0))
        {
            trim_ctrl_from_line(line, linelen);
            success = get_And_Validate_Integer_Input_Uint16(line, M_NULLPTR, ALLOW_UNIT_NONE, value);
        }
        safe_free(&line);
    }
    return success;
}

static bool read_sysfs_file_uint32(FILE* sysfsfile, uint32_t* value)
{
    bool success = false;
    if (sysfsfile != M_NULLPTR && value != M_NULLPTR)
    {
        char*   line      = M_NULLPTR;
        rsize_t linealloc = RSIZE_T_C(0);
        rsize_t linelen   = RSIZE_T_C(0);
        if (0 == safe_getline(&line, &linealloc, &linelen, sysfsfile) && linelen > RSIZE_T_C(0))
        {
            trim_ctrl_from_line(line, linelen);
            success = get_And_Validate_Integer_Input_Uint32(line, M_NULLPTR, ALLOW_UNIT_NONE, value);
        }
        safe_free(&line);
    }
    return success;
}

static void get_SYS_FS_ATA_Info(const char* inHandleLink, sysFSLowLevelDeviceInfo* sysFsInfo)
{
#if defined(_DEBUG)
    print_str("ATA interface!\n");
#endif
    sysFsInfo->interface_type = IDE_INTERFACE;
    sysFsInfo->drive_type     = ATA_DRIVE;
    // get vendor and product IDs of the controller attached to this device.
    DECLARE_ZERO_INIT_ARRAY(char, fullPciPath, PATH_MAX);
    if (0 != safe_strcpy(fullPciPath, PATH_MAX, inHandleLink))
    {
        return;
    }

    fullPciPath[0] = '/';
    fullPciPath[1] = 's';
    fullPciPath[2] = 'y';
    fullPciPath[3] = 's';
    fullPciPath[4] = '/';
    if (0 != safe_memmove(&fullPciPath[5], PATH_MAX - 5, &fullPciPath[6], safe_strlen(fullPciPath)))
    {
        return;
    }
    if (0 != safe_strcpy(sysFsInfo->fullDevicePath, OPENSEA_PATH_MAX, fullPciPath))
    {
        return;
    }
    intptr_t newStrLen =
        M_REINTERPRET_CAST(intptr_t, strstr(fullPciPath, "/ata")) - M_REINTERPRET_CAST(intptr_t, fullPciPath);
    if (newStrLen > 0)
    {
        char* pciPath = M_REINTERPRET_CAST(char*, safe_calloc(PATH_MAX, sizeof(char)));
        if (pciPath)
        {
            if (snprintf_err_handle(pciPath, PATH_MAX, "%.*s/vendor", C_CAST(int, newStrLen), fullPciPath) < 0)
            {
                safe_free(&pciPath);
                return;
            }
            FILE*   temp        = M_NULLPTR;
            errno_t fileopenerr = safe_fopen(&temp, pciPath, "r");
            if (fileopenerr == 0 && temp != M_NULLPTR)
            {
                sysFsInfo->adapter_info.vendorIDValid = read_sysfs_file_uint32(temp, &sysFsInfo->adapter_info.vendorID);
                close_sysfs_file(&temp);
            }
            pciPath = dirname(pciPath); // remove vendor from the end
            if (0 != safe_strcat(pciPath, PATH_MAX, "/device"))
            {
                safe_free(&pciPath);
                return;
            }
            fileopenerr = safe_fopen(&temp, pciPath, "r");
            if (fileopenerr == 0 && temp != M_NULLPTR)
            {
                sysFsInfo->adapter_info.productIDValid =
                    read_sysfs_file_uint32(temp, &sysFsInfo->adapter_info.productID);
                close_sysfs_file(&temp);
            }
            // Store revision data. This seems to be in the bcdDevice file.
            pciPath = dirname(pciPath); // remove device from the end
            if (0 != safe_strcat(pciPath, PATH_MAX, "/revision"))
            {
                safe_free(&pciPath);
                return;
            }
            fileopenerr = safe_fopen(&temp, pciPath, "r");
            if (fileopenerr == 0 && temp != M_NULLPTR)
            {
                sysFsInfo->adapter_info.revisionValid = read_sysfs_file_uint32(temp, &sysFsInfo->adapter_info.revision);
                close_sysfs_file(&temp);
            }
            // Get Driver Information.
            pciPath = dirname(pciPath); // remove driver from the end
            if (0 != safe_strcat(pciPath, PATH_MAX, "/driver"))
            {
                safe_free(&pciPath);
                return;
            }
            char* driverPath = M_REINTERPRET_CAST(char*, safe_calloc(OPENSEA_PATH_MAX, sizeof(char)));
            if (driverPath == M_NULLPTR)
            {
                safe_free(&pciPath);
                return;
            }
            ssize_t len = readlink(pciPath, driverPath, OPENSEA_PATH_MAX);
            if (len != SSIZE_T_C(-1))
            {
                get_Driver_Version_Info_From_Path(driverPath, sysFsInfo);
            }
            safe_free(&driverPath);
            safe_free(&pciPath);
            sysFsInfo->adapter_info.infoType = ADAPTER_INFO_PCI;
        }
    }
}

static M_INLINE bool get_usb_file_id_hex(FILE* usbFile, uint32_t* hexvalue)
{
    bool success = false;

    if (usbFile != M_NULLPTR && hexvalue != M_NULLPTR)
    {
        char*   line      = M_NULLPTR;
        rsize_t linealloc = RSIZE_T_C(0);
        rsize_t linelen   = RSIZE_T_C(0);
        if (0 == safe_getline(&line, &linealloc, &linelen, usbFile) && linelen > RSIZE_T_C(0))
        {
            unsigned long temp = 0UL;
            if (0 != safe_strtoul(&temp, line, M_NULLPTR, BASE_16_HEX))
            {
                success = false;
            }
            else
            {
                if (temp <= UINT32_MAX) // make sure this is in range before considering this successful
                {
                    *hexvalue = M_STATIC_CAST(uint32_t, temp);
                    success   = true;
                }
            }
        }
        safe_free(&line);
    }
    return success;
}

static void get_SYS_FS_USB_Info(const char* inHandleLink, sysFSLowLevelDeviceInfo* sysFsInfo)
{
#if defined(_DEBUG)
    print_str("USB interface!\n");
#endif
    sysFsInfo->interface_type = USB_INTERFACE;
    sysFsInfo->drive_type     = SCSI_DRIVE; // changed later depending on what passthrough the USB adapter supports
    // set the USB VID and PID. NOTE: There may be a better way to do this, but this seems to work for now.
    DECLARE_ZERO_INIT_ARRAY(char, fullPciPath, PATH_MAX);
    if (0 != safe_strcpy(fullPciPath, PATH_MAX, inHandleLink))
    {
        return;
    }

    fullPciPath[0] = '/';
    fullPciPath[1] = 's';
    fullPciPath[2] = 'y';
    fullPciPath[3] = 's';
    fullPciPath[4] = '/';
    if (0 != safe_memmove(&fullPciPath[5], PATH_MAX - 5, &fullPciPath[6], safe_strlen(fullPciPath)))
    {
        return;
    }
    if (0 != safe_strcpy(sysFsInfo->fullDevicePath, OPENSEA_PATH_MAX, fullPciPath))
    {
        return;
    }
    intptr_t newStrLen =
        M_REINTERPRET_CAST(intptr_t, strstr(fullPciPath, "/host")) - M_REINTERPRET_CAST(intptr_t, fullPciPath);
    if (newStrLen > 0 && M_STATIC_CAST(rsize_t, newStrLen) < RSIZE_MAX)
    {
        char* usbPath = M_REINTERPRET_CAST(char*, safe_calloc(PATH_MAX, sizeof(char)));
        if (usbPath)
        {
            if (0 != safe_strncpy(usbPath, PATH_MAX, fullPciPath, M_STATIC_CAST(rsize_t, newStrLen)))
            {
                safe_free(&usbPath);
                return;
            }
            usbPath = dirname(usbPath);
            if (usbPath == M_NULLPTR)
            {
                safe_free(&usbPath);
                return;
            }
            // printf("full USB Path = %s\n", usbPath);
            // now that the path is correct, we need to read the files idVendor and idProduct
            if (0 != safe_strcat(usbPath, PATH_MAX, "/idVendor"))
            {
                safe_free(&usbPath);
                return;
            }
            // printf("idVendor USB Path = %s\n", usbPath);
            FILE*   temp        = M_NULLPTR;
            errno_t fileopenerr = safe_fopen(&temp, usbPath, "r");
            if (fileopenerr == 0 && temp != M_NULLPTR)
            {
                sysFsInfo->adapter_info.vendorIDValid = get_usb_file_id_hex(temp, &sysFsInfo->adapter_info.vendorID);
                close_sysfs_file(&temp);
            }
            usbPath = dirname(usbPath); // remove idVendor from the end
            // printf("full USB Path = %s\n", usbPath);
            if (0 != safe_strcat(usbPath, PATH_MAX, "/idProduct"))
            {
                safe_free(&usbPath);
                return;
            }
            // printf("idProduct USB Path = %s\n", usbPath);
            fileopenerr = safe_fopen(&temp, usbPath, "r");
            if (fileopenerr == 0 && temp != M_NULLPTR)
            {
                sysFsInfo->adapter_info.productIDValid = get_usb_file_id_hex(temp, &sysFsInfo->adapter_info.productID);
                close_sysfs_file(&temp);
            }
            // Store revision data. This seems to be in the bcdDevice file.
            usbPath = dirname(usbPath); // remove idProduct from the end
            if (0 != safe_strcat(usbPath, PATH_MAX, "/bcdDevice"))
            {
                safe_free(&usbPath);
                return;
            }
            fileopenerr = safe_fopen(&temp, usbPath, "r");
            if (fileopenerr == 0 && temp != M_NULLPTR)
            {
                sysFsInfo->adapter_info.revisionValid = get_usb_file_id_hex(temp, &sysFsInfo->adapter_info.revision);
                close_sysfs_file(&temp);
            }
            // Get Driver Information.
            usbPath = dirname(usbPath); // remove idProduct from the end
            if (0 != safe_strcat(usbPath, PATH_MAX, "/driver"))
            {
                safe_free(&usbPath);
                return;
            }
            char* driverPath = M_REINTERPRET_CAST(char*, safe_calloc(OPENSEA_PATH_MAX, sizeof(char)));
            if (driverPath == M_NULLPTR)
            {
                safe_free(&usbPath);
                return;
            }
            ssize_t len = readlink(usbPath, driverPath, OPENSEA_PATH_MAX);
            if (len != SSIZE_T_C(-1))
            {
                get_Driver_Version_Info_From_Path(driverPath, sysFsInfo);
            }
            safe_free(&driverPath);
            safe_free(&usbPath);
            sysFsInfo->adapter_info.infoType = ADAPTER_INFO_USB;
        }
    }
}

static bool get_ieee1394_ids(FILE*     idFile,
                             uint32_t* vendorID,
                             uint32_t* productID,
                             uint32_t* specifierID,
                             uint32_t* revision)
{
    bool success = false;
    if (idFile != M_NULLPTR && vendorID != M_NULLPTR && productID != M_NULLPTR && specifierID != M_NULLPTR &&
        revision != M_NULLPTR)
    {
        char*   line      = M_NULLPTR;
        rsize_t linealloc = RSIZE_T_C(0);
        rsize_t linelen   = RSIZE_T_C(0);
        if (0 == safe_getline(&line, &linealloc, &linelen, idFile) && linelen > RSIZE_T_C(0))
        {
            // line format: ieee1394:venXXXXXXXXmoXXXXXXXXspXXXXXXXXverXXXXXXXX
            // all values are hex
            // verify file starts with interface
            if (strstr(line, "ieee1394") != M_NULLPTR)
            {
                // offset past the "ven" in the string
                char*         endptr    = M_NULLPTR;
                char*         stroffset = strchr(line, ':') + 3; // 3 = length of "ven" in file's format shown above
                unsigned long temp      = 0UL;
                bool          parsing   = true;
                // parse each part with strtoul
                success = true; // assume this works until we hit a failure below
                do
                {
                    if (stroffset == M_NULLPTR)
                    {
                        success = false;
                        parsing = false;
                        break;
                    }
                    if (0 != safe_strtoul(&temp, stroffset, &endptr, BASE_16_HEX))
                    {
                        success = false;
                        parsing = false;
                    }
                    else if (strstr(endptr, "mo") == endptr)
                    {
                        if (temp <= UINT32_MAX)
                        {
                            *vendorID = M_STATIC_CAST(uint32_t, temp);
                            stroffset = endptr + 2;
                        }
                        else
                        {
                            parsing = false;
                            success = false;
                        }
                    }
                    else if (strstr(endptr, "sp") == endptr)
                    {
                        if (temp <= UINT32_MAX)
                        {
                            *productID = M_STATIC_CAST(uint32_t, temp);
                            stroffset  = endptr + 2;
                        }
                        else
                        {
                            parsing = false;
                            success = false;
                        }
                    }
                    else if (strstr(endptr, "ver") == endptr)
                    {
                        if (temp <= UINT32_MAX)
                        {
                            *specifierID = M_STATIC_CAST(uint32_t, temp);
                            stroffset    = endptr + 3;
                        }
                        else
                        {
                            parsing = false;
                            success = false;
                        }
                    }
                    else if (endptr[0] == '\0') // end of the line
                    {
                        if (temp <= UINT32_MAX)
                        {
                            *revision = M_STATIC_CAST(uint32_t, temp);
                            parsing   = false; // we are now done parsing so set this flag
                        }
                        else
                        {
                            parsing = false;
                        }
                    }
                    else // this is an error case, so assume done and failure
                    {
                        parsing = false;
                        success = false;
                    }
                } while (parsing);
            }
        }
        safe_free(&line);
    }
    return success;
}

static void get_SYS_FS_1394_Info(const char* inHandleLink, sysFSLowLevelDeviceInfo* sysFsInfo)
{
#if defined(_DEBUG)
    print_str("FireWire interface!\n");
#endif
    sysFsInfo->interface_type = IEEE_1394_INTERFACE;
    sysFsInfo->drive_type     = SCSI_DRIVE; // changed later if detected as ATA
    DECLARE_ZERO_INIT_ARRAY(char, fullFWPath, PATH_MAX);
    if (0 != safe_strcpy(fullFWPath, PATH_MAX, inHandleLink))
    {
        return;
    }

    fullFWPath[0] = '/';
    fullFWPath[1] = 's';
    fullFWPath[2] = 'y';
    fullFWPath[3] = 's';
    fullFWPath[4] = '/';
    if (0 != safe_memmove(&fullFWPath[5], PATH_MAX - 5, &fullFWPath[6], safe_strlen(fullFWPath)))
    {
        return;
    }
    if (0 != safe_strcpy(sysFsInfo->fullDevicePath, OPENSEA_PATH_MAX, fullFWPath))
    {
        return;
    }
    // now we need to go up a few directories to get the modalias file to parse
    intptr_t newStrLen =
        M_REINTERPRET_CAST(intptr_t, strstr(fullFWPath, "/host")) - M_REINTERPRET_CAST(intptr_t, fullFWPath);
    if (newStrLen > 0)
    {
        char* fwPath = M_REINTERPRET_CAST(char*, safe_calloc(PATH_MAX, sizeof(char)));
        if (fwPath)
        {
            if (snprintf_err_handle(fwPath, PATH_MAX, "%.*s/modalias", C_CAST(int, newStrLen), fullFWPath) < 0)
            {
                safe_free(&fwPath);
                return;
            }
            // printf("full FW Path = %s\n", dirname(fwPath));
            // printf("modalias FW Path = %s\n", fwPath);
            FILE*   temp        = M_NULLPTR;
            errno_t fileopenerr = safe_fopen(&temp, fwPath, "r");
            if (fileopenerr == 0 && temp != M_NULLPTR)
            {
                // This file contains everything in one place. Otherwise we would need to parse multiple files at
                // slightly different paths to get everything - TJE
                if (get_ieee1394_ids(temp, &sysFsInfo->adapter_info.vendorID, &sysFsInfo->adapter_info.productID,
                                     &sysFsInfo->adapter_info.specifierID, &sysFsInfo->adapter_info.revision))
                {
                    sysFsInfo->adapter_info.vendorIDValid    = true;
                    sysFsInfo->adapter_info.productIDValid   = true;
                    sysFsInfo->adapter_info.specifierIDValid = true;
                    sysFsInfo->adapter_info.revisionValid    = true;
                    // printf("Got vendor ID as %" PRIX16 "h\n", sysFsInfo->adapter_info.vendorID);
                    // printf("Got product ID as %" PRIX16 "h\n", sysFsInfo->adapter_info.productID);
                    // printf("Got specifier ID as %" PRIX16 "h\n", sysFsInfo->adapter_info.specifierID);
                    // printf("Got revision ID as %" PRIX16 "h\n", sysFsInfo->adapter_info.revision);
                }
                close_sysfs_file(&temp);
            }
            sysFsInfo->adapter_info.infoType = ADAPTER_INFO_IEEE1394;
            // Get Driver Information.
            fwPath = dirname(fwPath); // remove idProduct from the end
            if (0 != safe_strcat(fwPath, PATH_MAX, "/driver"))
            {
                safe_free(&fwPath);
                return;
            }
            char* driverPath = M_REINTERPRET_CAST(char*, safe_calloc(OPENSEA_PATH_MAX, sizeof(char)));
            if (!driverPath)
            {
                safe_free(&fwPath);
                return;
            }
            ssize_t len = readlink(fwPath, driverPath, OPENSEA_PATH_MAX);
            if (len != SSIZE_T_C(-1))
            {
                get_Driver_Version_Info_From_Path(driverPath, sysFsInfo);
            }
            safe_free(&driverPath);
            safe_free(&fwPath);
        }
    }
}

static void get_SYS_FS_SCSI_Info(const char* inHandleLink, sysFSLowLevelDeviceInfo* sysFsInfo)
{
#if defined(_DEBUG)
    print_str("SCSI interface!\n");
#endif
    sysFsInfo->interface_type = SCSI_INTERFACE;
    sysFsInfo->drive_type     = SCSI_DRIVE;
    // get vendor and product IDs of the controller attached to this device.

    DECLARE_ZERO_INIT_ARRAY(char, fullPciPath, PATH_MAX);
    if (0 != safe_strcpy(fullPciPath, PATH_MAX, inHandleLink))
    {
        return;
    }

    fullPciPath[0] = '/';
    fullPciPath[1] = 's';
    fullPciPath[2] = 'y';
    fullPciPath[3] = 's';
    fullPciPath[4] = '/';
    if (0 != safe_memmove(&fullPciPath[5], PATH_MAX - 5, &fullPciPath[6], safe_strlen(fullPciPath)))
    {
        return;
    }
    if (0 != safe_strcpy(sysFsInfo->fullDevicePath, OPENSEA_PATH_MAX, fullPciPath))
    {
        return;
    }
    // need to trim the path down now since it can vary by controller:
    // adaptec: /sys/devices/pci0000:00/0000:00:02.0/0000:02:00.0/host0/target0:1:0/0:1:0:0/scsi_generic/sg2
    // lsi:
    // /sys/devices/pci0000:00/0000:00:02.0/0000:02:00.0/host0/port-0:16/end_device-0:16/target0:0:16/0:0:16:0/scsi_generic/sg4
    // The best way seems to break by the word "host" at this time.
    // printf("Full pci path: %s\n", fullPciPath);
    // printf("/host location string: %s\n", strstr(fullPciPath, "/host"));
    // printf("FULL: %" PRIXPTR "\t/HOST: %" PRIXPTR "\n", C_CAST(uintptr_t, fullPciPath), C_CAST(uintptr_t,
    // strstr(fullPciPath, "/host")));
    intptr_t newStrLen =
        M_REINTERPRET_CAST(intptr_t, strstr(fullPciPath, "/host")) - M_REINTERPRET_CAST(intptr_t, fullPciPath);
    if (newStrLen > 0 && M_STATIC_CAST(rsize_t, newStrLen) < RSIZE_MAX)
    {
        char* pciPath = M_REINTERPRET_CAST(char*, safe_calloc(PATH_MAX, sizeof(char)));
        if (pciPath)
        {
            if (snprintf_err_handle(pciPath, PATH_MAX, "%.*s/vendor", C_CAST(int, newStrLen), fullPciPath) < 0)
            {
                safe_free(&pciPath);
                return;
            }
            FILE*   temp        = M_NULLPTR;
            errno_t fileopenerr = safe_fopen(&temp, pciPath, "r");
            if (fileopenerr == 0 && temp != M_NULLPTR)
            {
                sysFsInfo->adapter_info.vendorIDValid = read_sysfs_file_uint32(temp, &sysFsInfo->adapter_info.vendorID);
                close_sysfs_file(&temp);
            }
            pciPath = dirname(pciPath); // remove vendor from the end
            if (0 != safe_strcat(pciPath, PATH_MAX, "/device"))
            {
                safe_free(&pciPath);
                return;
            }
            fileopenerr = safe_fopen(&temp, pciPath, "r");
            if (fileopenerr == 0 && temp != M_NULLPTR)
            {
                sysFsInfo->adapter_info.productIDValid =
                    read_sysfs_file_uint32(temp, &sysFsInfo->adapter_info.productID);
                close_sysfs_file(&temp);
            }
            // Store revision data. This seems to be in the bcdDevice file.
            pciPath = dirname(pciPath); // remove device from the end
            if (0 != safe_strcat(pciPath, PATH_MAX, "/revision"))
            {
                safe_free(&pciPath);
                return;
            }
            fileopenerr = safe_fopen(&temp, pciPath, "r");
            if (fileopenerr == 0 && temp != M_NULLPTR)
            {
                sysFsInfo->adapter_info.revisionValid = read_sysfs_file_uint32(temp, &sysFsInfo->adapter_info.revision);
                close_sysfs_file(&temp);
            }
            // Store Driver Information
            pciPath = dirname(pciPath);
            if (0 != safe_strcat(pciPath, PATH_MAX, "/driver"))
            {
                safe_free(&pciPath);
                return;
            }
            char* driverPath = M_REINTERPRET_CAST(char*, safe_calloc(OPENSEA_PATH_MAX, sizeof(char)));
            if (driverPath == M_NULLPTR)
            {
                safe_free(&pciPath);
                return;
            }
            if (SSIZE_T_C(-1) != readlink(pciPath, driverPath, OPENSEA_PATH_MAX))
            {
                get_Driver_Version_Info_From_Path(driverPath, sysFsInfo);
            }
            // printf("\nPath: %s\tname: %s", sysFsInfo->driver_info.driverPath,
            safe_free(&driverPath);
            sysFsInfo->adapter_info.infoType = ADAPTER_INFO_PCI;
            safe_free(&pciPath);
        }
    }
}

static bool parse_Linux_SCSI_Address(const char* scsiAddress, sysFSLowLevelDeviceInfo* sysFsInfo)
{
    DECLARE_ZERO_INIT_ARRAY(uint8_t, components, 4);
    bool valid = scsiAddress != M_NULLPTR;
    for (size_t component = 0; valid && component < 4; ++component)
    {
        unsigned long value = 0UL;
        char* end = M_NULLPTR;
        if (!safe_isdigit(*scsiAddress) ||
            safe_strtoul(&value, scsiAddress, &end, BASE_10_DECIMAL) != 0 || value > UINT8_MAX ||
            end == M_NULLPTR || (component < 3 ? *end != ':' : *end != '\0'))
        {
            valid = false;
            break;
        }
        components[component] = M_STATIC_CAST(uint8_t, value);
        scsiAddress = end + (component < 3 ? 1 : 0);
    }
    if (valid)
    {
        sysFsInfo->scsiAddress.host = components[0];
        sysFsInfo->scsiAddress.channel = components[1];
        sysFsInfo->scsiAddress.target = components[2];
        sysFsInfo->scsiAddress.lun = components[3];
    }
    sysFsInfo->scsiAddressValid = valid;
    return valid;
}

static void get_SYS_FS_SCSI_Address(const char* inHandleLink, sysFSLowLevelDeviceInfo* sysFsInfo)
{
    char* handle = M_NULLPTR;
    if (0 != safe_strdup(&handle, inHandleLink) || handle == M_NULLPTR)
    {
        return;
    }
    parse_Linux_SCSI_Address(basename(dirname(dirname(handle))), sysFsInfo);
    safe_free(&handle);
}

static void get_BSG_Handle_SCSI_Address(const char* handle, sysFSLowLevelDeviceInfo* sysFsInfo)
{
    if (!sysFsInfo->scsiAddressValid && strncmp(handle, "/dev/bsg/", 9) == 0)
    {
        parse_Linux_SCSI_Address(handle + 9, sysFsInfo);
    }
}

// read type or inquiry files, queue depth.
// TODO: read other files in this structure that could be useful??? mn, vendor, revision, sas_address
// NOTE: not all files will exist for all devices/types
// NOTE: SAS, SCSI, SATA, USB will all use this since they all are treated as SCSI devices by the OS.
//       NVMe will need a different set of instructions/things to do.
// NOTE: This counts on "full device path" being set in sysFsInfo already (which it should be)
static void get_Linux_SYS_FS_SCSI_Device_File_Info(sysFSLowLevelDeviceInfo* sysFsInfo)
{
    DECLARE_ZERO_INIT_ARRAY(char, fullPathBuffer, PATH_MAX);
    char* fullPath = &fullPathBuffer[0];
    if (0 != safe_strcpy(fullPath, PATH_MAX, sysFsInfo->fullDevicePath))
    {
        return;
    }
    if (0 != safe_strcat(fullPath, PATH_MAX, "/device/type"))
    {
        return;
    }
    FILE*   temp        = M_NULLPTR;
    errno_t fileopenerr = safe_fopen(&temp, fullPath, "r");
    if (fileopenerr == 0 && temp != M_NULLPTR)
    {
        uint8_t scsiDeviceType = UINT8_C(0);
        sysFsInfo->scsiDevType = PERIPHERAL_UNKNOWN_OR_NO_DEVICE_TYPE;
        if (read_sysfs_file_uint8(temp, &scsiDeviceType))
        {
            sysFsInfo->scsiDevType = M_STATIC_CAST(eSCSIPeripheralDeviceType, scsiDeviceType);
        }
        close_sysfs_file(&temp);
    }
    else
    {
        // could not open the type file, so try the inquiry file and read the first byte as raw binary since this is how
        // this file is stored
        fullPath = dirname(fullPath);
        if (0 != safe_strcat(fullPath, PATH_MAX, "/inquiry"))
        {
            return;
        }
        fileopenerr = safe_fopen(&temp, fullPath, "rb");
        if (fileopenerr == 0 && temp != M_NULLPTR)
        {
            uint8_t peripheralType = UINT8_C(0);
            if (SIZE_T_C(1) == fread(&peripheralType, sizeof(uint8_t), SIZE_T_C(1), temp))
            {
                sysFsInfo->scsiDevType = get_bit_range_uint8(peripheralType, 4, 0);
            }
            close_sysfs_file(&temp);
        }
    }
    fullPath = dirname(fullPath);
    if (0 != safe_strcat(fullPath, PATH_MAX, "/queue_depth"))
    {
        return;
    }
    fileopenerr = safe_fopen(&temp, fullPath, "r");
    if (fileopenerr == 0 && temp != M_NULLPTR)
    {
        if (!read_sysfs_file_uint16(temp, &sysFsInfo->queueDepth))
        {
            sysFsInfo->queueDepth = UINT16_C(0);
        }
        close_sysfs_file(&temp);
    }
}

// while similar to the function below, this is used only by get_Device to set up some fields in the device structure
// for the above layers this function gets the following info:
//  pcie/usb product ID, vendor ID, revision ID, sets the interface type, ieee1394 specifier ID, and sets the handle
//  mapping for SD/BSG
// this also calls the function to get the driver version info as well as the name of the driver as a string.
// TODO: Also output the full device path from the read link???
//       get the SCSI peripheral device type to help decide when to scan for RAIDs on a given handle
// handle nvme-generic handles???
// handle looking up nvme controller handle from a namespace handle???
// handle /dev/disk/by-<> lookups. These are links to /dev/sd or /dev/nvme, etc. We can convert these first, then
// convert again to sd/sg/nvme as needed
static void get_Linux_SYS_FS_Info(const char* handle, sysFSLowLevelDeviceInfo* sysFsInfo)
{
    // check if it's a block handle, bsg, or scsi_generic handle, then setup the path we need to read.
    if (handle && sysFsInfo)
    {
        if (strstr(handle, "nvme") != M_NULLPTR)
        {
            sysFsInfo->interface_type = NVME_INTERFACE;
            sysFsInfo->drive_type     = NVME_DRIVE;
            if (safe_strcpy(sysFsInfo->primaryHandleStr, OS_HANDLE_NAME_MAX_LENGTH, handle) != 0)
            {
                perror("Error copying NVMe handle in get_Linux_SYS_FS_Info");
                return;
            }
        }
        else // not NVMe, so we need to do some investigation of the handle. NOTE: this requires 2.6 and later kernel
             // since it reads a link in the /sys/class/ filesystem
        {
            struct stat handleStat;
            M_INITIALIZE_STRUCTURE(&handleStat, sizeof(handleStat));
            bool isBlockNode = stat(handle, &handleStat) == 0 && S_ISBLK(handleStat.st_mode);
            // bool incomingBlock = false; // only set for SD!
            bool incomingBSG = false;
            bool incomingSG  = false;
            DECLARE_ZERO_INIT_ARRAY(char, incomingHandleClassPath, PATH_MAX);
            if (0 != safe_strcat(incomingHandleClassPath, PATH_MAX, "/sys/class/"))
            {
                return;
            }
            if (isBlockNode || is_Block_Device_Handle(handle))
            {
                // incomingBlock = true;
                if (0 != safe_strcat(incomingHandleClassPath, PATH_MAX, "block/"))
                {
                    return;
                }
            }
            else if (is_Block_SCSI_Generic_Handle(handle))
            {
                incomingBSG = true;
                if (0 != safe_strcat(incomingHandleClassPath, PATH_MAX, "bsg/"))
                {
                    return;
                }
            }
            else if (is_SCSI_Generic_Handle(handle))
            {
                incomingSG = true;
                if (0 != safe_strcat(incomingHandleClassPath, PATH_MAX, "scsi_generic/"))
                {
                    return;
                }
            }
            else
            {
                // unknown. Time to exit gracefully
                sysFsInfo->interface_type = SCSI_INTERFACE;
                sysFsInfo->drive_type     = UNKNOWN_DRIVE;
                return;
            }
            // first make sure this directory exists
            struct stat inHandleStat;
            M_INITIALIZE_STRUCTURE(&inHandleStat, sizeof(struct stat));
            if (stat(incomingHandleClassPath, &inHandleStat) == 0 && S_ISDIR(inHandleStat.st_mode))
            {
                char* duphandle = M_NULLPTR;
                if (0 != safe_strdup(&duphandle, handle) || duphandle == M_NULLPTR)
                {
                    return;
                }
                const char* basehandle = basename(duphandle);
                struct stat link;
                M_INITIALIZE_STRUCTURE(&link, sizeof(struct stat));
                if (0 != safe_strcat(incomingHandleClassPath, PATH_MAX, basehandle))
                {
                    safe_free(&duphandle);
                    return;
                }
                // now read the link with the handle appended on the end
                if (lstat(incomingHandleClassPath, &link) == 0 && S_ISLNK(link.st_mode))
                {
                    DECLARE_ZERO_INIT_ARRAY(char, inHandleLink, PATH_MAX);
                    ssize_t handleLinkLength = readlink(incomingHandleClassPath, inHandleLink, PATH_MAX - 1);
                    if (handleLinkLength > 0 && handleLinkLength < PATH_MAX - 1)
                    {
                        inHandleLink[handleLinkLength] = '\0';
                        // Read the link and set up all the fields we want to setup.
                        // Start with setting the device interface
                        // example ata device link:
                        // ../../devices/pci0000:00/0000:00:1f.2/ata8/host8/target8:0:0/8:0:0:0/scsi_generic/sg2 example
                        // usb device link:
                        // ../../devices/pci0000:00/0000:00:1c.1/0000:03:00.0/usb4/4-1/4-1:1.0/host21/target21:0:0/21:0:0:0/scsi_generic/sg4
                        // example sas device link:
                        // ../../devices/pci0000:00/0000:00:1c.0/0000:02:00.0/host0/port-0:0/end_device-0:0/target0:0:0/0:0:0:0/scsi_generic/sg3
                        // example firewire device link:
                        // ../../devices/pci0000:00/0000:00:1c.5/0000:04:00.0/0000:05:09.0/0000:0b:00.0/0000:0c:02.0/fw1/fw1.0/host13/target13:0:0/13:0:0:0/scsi_generic/sg3
                        // example sata over sas device link:
                        // ../../devices/pci0000:00/0000:00:1c.0/0000:02:00.0/host0/port-0:1/end_device-0:1/target0:0:1/0:0:1:0/scsi_generic/sg5
                        if (strstr(inHandleLink, "ata"))
                        {
                            get_SYS_FS_ATA_Info(inHandleLink, sysFsInfo);
                        }
                        else if (strstr(inHandleLink, "usb"))
                        {
                            get_SYS_FS_USB_Info(inHandleLink, sysFsInfo);
                        }
                        else if (strstr(inHandleLink, "fw"))
                        {
                            get_SYS_FS_1394_Info(inHandleLink, sysFsInfo);
                        }
                        // if the link doesn't contain ata or usb in it, then we are assuming it's scsi since scsi
                        // doesn't have a nice simple string to check
                        else
                        {
                            get_SYS_FS_SCSI_Info(inHandleLink, sysFsInfo);
                        }
                        get_Linux_SYS_FS_SCSI_Device_File_Info(sysFsInfo);

                        char* baseLink = basename(inHandleLink);
                        if (incomingBSG) // set incoming bsg to tertiary
                        {
                            if (snprintf_err_handle(sysFsInfo->tertiaryHandleStr, OS_THIRD_HANDLE_NAME_LENGTH,
                                                    "/dev/bsg/%s", baseLink) < 0)
                            {
                                safe_free(&duphandle);
                                return;
                            }
                        }
                        else if (incomingSG) // set incoming sg to primary
                        {
                            if (snprintf_err_handle(sysFsInfo->primaryHandleStr, OS_HANDLE_NAME_MAX_LENGTH, "/dev/%s",
                                                    baseLink) < 0)
                            {
                                safe_free(&duphandle);
                                return;
                            }
                        }
                        else // set incoming sd to secondary
                        {
                            if (snprintf_err_handle(sysFsInfo->secondaryHandleStr, OS_SECOND_HANDLE_NAME_LENGTH,
                                                    "/dev/%s", baseLink) < 0)
                            {
                                safe_free(&duphandle);
                                return;
                            }
                        }

                        get_SYS_FS_SCSI_Address(inHandleLink, sysFsInfo);
                        // print_str("attempting to map the handle\n");
                        // Lastly, call the mapping function to get the matching block handle and check what we got to
                        // set ATAPI, TAPE or leave as-is. Setting these is necessary to prevent talking to ATAPI as HDD
                        // due to overlapping A1h opcode
                        char* blockHandle = M_NULLPTR;
                        char* genHandle   = M_NULLPTR;
                        char* bsgHandle   = M_NULLPTR;
                        if (SUCCESS == map_Block_To_Generic_Handle(handle, &genHandle, &blockHandle, &bsgHandle))
                        {
                            if (genHandle != M_NULLPTR)
                            {
#if defined(_DEBUG)
                                printf("genHandle = %s\t", genHandle);
#endif
                            }
                            if (blockHandle != M_NULLPTR)
                            {
#if defined(_DEBUG)
                                printf("blockHandle = %s\t", blockHandle);
#endif
                            }
                            if (bsgHandle != M_NULLPTR)
                            {
#if defined(_DEBUG)
                                printf("blockGenericHandle = %s", bsgHandle);
#endif
                            }
#if defined(_DEBUG)
                            printf("\n");
#endif

                            if (incomingSG)
                            {
                                if (bsgHandle != M_NULLPTR) // save tertiary handle name as bsg handle
                                {
                                    if (snprintf_err_handle(sysFsInfo->tertiaryHandleStr, OS_THIRD_HANDLE_NAME_LENGTH,
                                                            "/dev/bsg/%s", bsgHandle) < 0)
                                    {
                                        safe_free(&blockHandle);
                                        safe_free(&genHandle);
                                        safe_free(&bsgHandle);
                                        safe_free(&duphandle);
                                        return;
                                    }
                                }
                                if (blockHandle != M_NULLPTR) // save secondary handle name as block handle
                                {
                                    if (snprintf_err_handle(sysFsInfo->secondaryHandleStr, OS_SECOND_HANDLE_NAME_LENGTH,
                                                            "/dev/%s", blockHandle) < 0)
                                    {
                                        safe_free(&blockHandle);
                                        safe_free(&genHandle);
                                        safe_free(&bsgHandle);
                                        safe_free(&duphandle);
                                        return;
                                    }
                                }
                            }
                            else if (incomingBSG)
                            {
                                if (genHandle != M_NULLPTR) // save primary handle name as sg handle
                                {
                                    if (snprintf_err_handle(sysFsInfo->primaryHandleStr, OS_HANDLE_NAME_MAX_LENGTH,
                                                            "/dev/%s", genHandle) < 0)
                                    {
                                        safe_free(&blockHandle);
                                        safe_free(&genHandle);
                                        safe_free(&bsgHandle);
                                        safe_free(&duphandle);
                                        return;
                                    }
                                }
                                if (blockHandle != M_NULLPTR) // save secondary handle name as block handle
                                {
                                    if (snprintf_err_handle(sysFsInfo->secondaryHandleStr, OS_SECOND_HANDLE_NAME_LENGTH,
                                                            "/dev/%s", blockHandle) < 0)
                                    {
                                        safe_free(&blockHandle);
                                        safe_free(&genHandle);
                                        safe_free(&bsgHandle);
                                        safe_free(&duphandle);
                                        return;
                                    }
                                }
                            }
                            else // for block handle change the primary handle as well
                            {
                                if (bsgHandle != M_NULLPTR) // save tertiary handle name as bsg handle
                                {
                                    if (snprintf_err_handle(sysFsInfo->tertiaryHandleStr, OS_THIRD_HANDLE_NAME_LENGTH,
                                                            "/dev/bsg/%s", bsgHandle) < 0)
                                    {
                                        safe_free(&blockHandle);
                                        safe_free(&genHandle);
                                        safe_free(&bsgHandle);
                                        safe_free(&duphandle);
                                        return;
                                    }
                                }
                                if (genHandle != M_NULLPTR) // save primary handle name as sg handle
                                {
                                    if (snprintf_err_handle(sysFsInfo->primaryHandleStr, OS_HANDLE_NAME_MAX_LENGTH,
                                                            "/dev/%s", genHandle) < 0)
                                    {
                                        safe_free(&blockHandle);
                                        safe_free(&genHandle);
                                        safe_free(&bsgHandle);
                                        safe_free(&duphandle);
                                        return;
                                    }
                                }
                            }

                            if (blockHandle != M_NULLPTR)
                            {
                                if (strstr(blockHandle, "sr") || strstr(blockHandle, "scd"))
                                {
                                    sysFsInfo->drive_type = ATAPI_DRIVE;
                                }
                                else if (strstr(blockHandle, "st"))
                                {
                                    sysFsInfo->drive_type = LEGACY_TAPE_DRIVE;
                                }
                                else if (strstr(blockHandle, "ses"))
                                {
                                    // scsi enclosure services
                                }
                            }
                        }
                        // print_str("Finish handle mapping\n");
                        safe_free(&blockHandle);
                        safe_free(&genHandle);
                        safe_free(&bsgHandle);
                    }
                    else
                    {
                        // couldn't read the link...for who knows what reason...
                    }
                }
                else
                {
                    // Not a link...nothing further to do
                }
                safe_free(&duphandle);
            }
        }
    }
}

M_NULL_TERM_STRING(1)
M_PARAM_RO(1)
M_PARAM_RW(2)
static void set_Device_Fields_From_Handle(const char* M_NONNULL handle, tDevice* M_NONNULL device)
{
    sysFSLowLevelDeviceInfo sysFsInfo;
    M_INITIALIZE_STRUCTURE(&sysFsInfo, sizeof(sysFSLowLevelDeviceInfo));
    // set scsi interface and scsi drive until we know otherwise
    sysFsInfo.drive_type     = SCSI_DRIVE;
    sysFsInfo.interface_type = SCSI_INTERFACE;
    get_Linux_SYS_FS_Info(handle, &sysFsInfo);
    get_BSG_Handle_SCSI_Address(handle, &sysFsInfo);
    // now copy the saved data to tDevice. -TJE

    if (device != M_NULLPTR)
    {
        set_Device_DriveType(device, sysFsInfo.drive_type);
        device->drive_info.interface_type = sysFsInfo.interface_type;
        M_IGNORE_SAFE_ERRNO_CALL(
            safe_memcpy(&device->drive_info.adapter_info, sizeof(adapterInfo), &sysFsInfo.adapter_info,
                        sizeof(adapterInfo)),
            "Using exact same internal structure definition of adapterInfo so this should never fail");
        M_IGNORE_SAFE_ERRNO_CALL(
            safe_memcpy(&device->drive_info.driver_info, sizeof(driverInfo), &sysFsInfo.driver_info,
                        sizeof(driverInfo)),
            "Using exact same internal structure definition of driverInfo so this should never fail");
        if (safe_strlen(sysFsInfo.primaryHandleStr) >
            0) // This means we were able to get sg handle, either incoming or mapped through bsg or sd handle
        {
            char* dupHandle = M_NULLPTR;
            if (0 != safe_strdup(&dupHandle, sysFsInfo.primaryHandleStr) || dupHandle == M_NULLPTR)
            {
                set_Device_Name_In_tDevice(device, sysFsInfo.primaryHandleStr, M_NULLPTR);
            }
            else
            {
                set_Device_Name_In_tDevice(device, sysFsInfo.primaryHandleStr, basename(dupHandle));
            }
            safe_free(&dupHandle);
        }
        else // This is when the incoming handle was bsg or sd, and we were not able to map sg handle, in this case
             // fallback to set sd handle to primary name
        {
            if (safe_strlen(sysFsInfo.secondaryHandleStr) > 0) // if we get sd handle
            {
                DECLARE_ZERO_INIT_ARRAY(char, secondHandleButLongerToAvoidWarnings, OS_HANDLE_NAME_MAX_LENGTH);
                char* dupHandle = M_NULLPTR;
                M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(&secondHandleButLongerToAvoidWarnings, OS_HANDLE_NAME_MAX_LENGTH,
                                                     &sysFsInfo.secondaryHandleStr, OS_SECOND_HANDLE_NAME_LENGTH),
                                         "copying a small buffer to a bigger buffer will not overflow");
                if (0 != safe_strdup(&dupHandle, sysFsInfo.secondaryHandleStr) || dupHandle == M_NULLPTR)
                {
                    set_Device_Name_In_tDevice(device, secondHandleButLongerToAvoidWarnings, M_NULLPTR);
                }
                else
                {
                    set_Device_Name_In_tDevice(device, secondHandleButLongerToAvoidWarnings, basename(dupHandle));
                }
                safe_free(&dupHandle);
            }
        }
        if (safe_strlen(sysFsInfo.secondaryHandleStr) > 0)
        {
            char* dupSecond = M_NULLPTR;
            if (0 != safe_strdup(&dupSecond, sysFsInfo.secondaryHandleStr) || dupSecond == M_NULLPTR)
            {
                set_Second_Device_Name_In_tDevice(device, sysFsInfo.secondaryHandleStr, M_NULLPTR);
            }
            else
            {
                set_Second_Device_Name_In_tDevice(device, sysFsInfo.secondaryHandleStr, basename(dupSecond));
            }
            safe_free(&dupSecond);
            device->os_info.secondHandleValid = true;
        }
        if (safe_strlen(sysFsInfo.tertiaryHandleStr) > 0)
        {
            char* dupThird = M_NULLPTR;
            if (0 != safe_strdup(&dupThird, sysFsInfo.tertiaryHandleStr) || dupThird == M_NULLPTR)
            {
                set_Third_Device_Name_In_tDevice(device, sysFsInfo.tertiaryHandleStr, M_NULLPTR);
            }
            else
            {
                set_Third_Device_Name_In_tDevice(device, sysFsInfo.tertiaryHandleStr, basename(dupThird));
            }
            safe_free(&dupThird);
            device->os_info.thirdHandleValid = true;
        }

        // BSG lacks SG_GET_SCSI_ID; prefer sysfs identity, then its canonical H:C:T:L name.
        if (!device->os_info.scsiAddressValid && sysFsInfo.scsiAddressValid)
        {
            device->os_info.scsiAddressValid    = true;
            device->os_info.scsiAddress.host    = sysFsInfo.scsiAddress.host;
            device->os_info.scsiAddress.channel = sysFsInfo.scsiAddress.channel;
            device->os_info.scsiAddress.target  = sysFsInfo.scsiAddress.target;
            device->os_info.scsiAddress.lun     = sysFsInfo.scsiAddress.lun;
            device->drive_info.namespaceID     = C_CAST(uint32_t, sysFsInfo.scsiAddress.lun) + UINT32_C(1);
        }
    }
}

static eReturnValues find_Link_In_ClassPath(const char* classPath,
                                            const char* className,
                                            const char* inHandleDevicePath,
                                            char**      handleName)
{
    if (handleName == M_NULLPTR)
    {
        return BAD_PARAMETER;
    }
    eReturnValues   ret = UNKNOWN;
    struct dirent** classList = M_NULLPTR;

    int numberOfItems =
        scandir(classPath, &classList, M_NULLPTR /*not filtering anything. Just go through each item*/, alphasort);
    if (numberOfItems < 0)
    {
        return linux_Discovery_Error(errno);
    }

    for (int iter = 0; iter < numberOfItems && ret == UNKNOWN; ++iter)
    {
        size_t tempLen = safe_strlen(classPath) + safe_strlen(classList[iter]->d_name) + 1;
        char*  temp    = M_REINTERPRET_CAST(char*, safe_calloc(tempLen, sizeof(char)));
        if (temp == M_NULLPTR)
        {
            ret = MEMORY_FAILURE;
            break;
        }

        struct stat tempStat;
        M_INITIALIZE_STRUCTURE(&tempStat, sizeof(tempStat));
        int snprintfres = snprintf_err_handle(temp, tempLen, "%s%s", classPath, classList[iter]->d_name);
        if (snprintfres > 0 && lstat(temp, &tempStat) == 0 && S_ISLNK(tempStat.st_mode))
        {
            DECLARE_ZERO_INIT_ARRAY(char, candidatePath, PATH_MAX);
            DECLARE_ZERO_INIT_ARRAY(char, candidateDeviceLink, PATH_MAX);
            DECLARE_ZERO_INIT_ARRAY(char, candidateDevicePath, PATH_MAX);
            int pathLength = snprintf_err_handle(candidateDeviceLink, sizeof(candidateDeviceLink), "%s/device", temp);
            if (pathLength > 0 && pathLength < PATH_MAX && realpath(candidateDeviceLink, candidateDevicePath) != M_NULLPTR &&
                realpath(temp, candidatePath) != M_NULLPTR)
            {
                bool isPartition = false;
                if (strcmp(className, "block") == 0)
                {
                    DECLARE_ZERO_INIT_ARRAY(char, partitionPath, PATH_MAX);
                    pathLength = snprintf_err_handle(partitionPath, sizeof(partitionPath), "%s/partition", candidatePath);
                    struct stat partitionStat;
                    M_INITIALIZE_STRUCTURE(&partitionStat, sizeof(partitionStat));
                    isPartition = pathLength > 0 && pathLength < PATH_MAX && stat(partitionPath, &partitionStat) == 0;
                }
                if (!isPartition && strcmp(candidateDevicePath, inHandleDevicePath) == 0)
                {
                    ret = safe_strdup(handleName, classList[iter]->d_name) == 0 ? SUCCESS : MEMORY_FAILURE;
                }
            }
            else if (errno == ENOMEM)
            {
                ret = MEMORY_FAILURE;
            }
        }
        safe_free(&temp);
    }
    for (int classiter = 0; classiter < numberOfItems; ++classiter)
    {
        safe_free_dirent(&classList[classiter]);
    }
    safe_free_dirent(M_REINTERPRET_CAST(struct dirent**, &classList));

    return ret;
}

typedef struct LinuxPathList
{
    char** paths;
    size_t count;
    size_t capacity;
} LinuxPathList;

static void free_Linux_Path_List(LinuxPathList* pathList)
{
    if (pathList != M_NULLPTR)
    {
        for (size_t index = 0; index < pathList->count; ++index)
        {
            safe_free(&pathList->paths[index]);
        }
        safe_free_core(M_REINTERPRET_CAST(void**, &pathList->paths));
        pathList->count    = 0;
        pathList->capacity = 0;
    }
}

static bool linux_Path_List_Contains(const LinuxPathList* pathList, const char* path)
{
    for (size_t index = 0; pathList != M_NULLPTR && index < pathList->count; ++index)
    {
        if (strcmp(pathList->paths[index], path) == 0)
        {
            return true;
        }
    }
    return false;
}

static eReturnValues add_Linux_Path(LinuxPathList* pathList, const char* path)
{
    if (linux_Path_List_Contains(pathList, path))
    {
        return SUCCESS;
    }
    if (pathList->count == pathList->capacity)
    {
        size_t newCapacity = pathList->capacity ? pathList->capacity * 2 : 8;
        if (newCapacity < pathList->capacity || newCapacity > SIZE_MAX / sizeof(char*))
        {
            return MEMORY_FAILURE;
        }
        char** newPaths = M_REINTERPRET_CAST(char**, safe_realloc(pathList->paths, newCapacity * sizeof(char*)));
        if (newPaths == M_NULLPTR)
        {
            return MEMORY_FAILURE;
        }
        pathList->paths    = newPaths;
        pathList->capacity = newCapacity;
    }
    if (0 != safe_strdup(&pathList->paths[pathList->count], path))
    {
        return MEMORY_FAILURE;
    }
    ++pathList->count;
    return SUCCESS;
}

static eReturnValues get_Block_Sysfs_Path(const char* blockPath, char* sysfsPath, size_t sysfsPathSize)
{
    if (sysfsPathSize < PATH_MAX)
    {
        return BAD_PARAMETER;
    }
    struct stat blockStat;
    M_INITIALIZE_STRUCTURE(&blockStat, sizeof(blockStat));
    if (stat(blockPath, &blockStat) != 0)
    {
        return linux_Discovery_Error(errno);
    }
    if (!S_ISBLK(blockStat.st_mode))
    {
        return NOT_SUPPORTED;
    }

    const char*     blockClassPath = "/sys/class/block/";
    struct dirent** classList      = M_NULLPTR;
    int numberOfItems = scandir(blockClassPath, &classList, M_NULLPTR, alphasort);
    if (numberOfItems < 0)
    {
        return linux_Discovery_Error(errno);
    }

    eReturnValues ret = DEVICE_INVALID;
    for (int index = 0; index < numberOfItems; ++index)
    {
        if (classList[index]->d_name[0] == '.')
        {
            continue;
        }
        DECLARE_ZERO_INIT_ARRAY(char, classEntry, PATH_MAX);
        DECLARE_ZERO_INIT_ARRAY(char, devNode, PATH_MAX);
        int classLength = snprintf_err_handle(classEntry, sizeof(classEntry), "%s%s", blockClassPath,
                                              classList[index]->d_name);
        int nodeLength = snprintf_err_handle(devNode, sizeof(devNode), "/dev/%s", classList[index]->d_name);
        if (classLength < 0 || classLength >= PATH_MAX || nodeLength < 0 || nodeLength >= PATH_MAX)
        {
            ret = FAILURE;
            break;
        }

        struct stat candidateStat;
        M_INITIALIZE_STRUCTURE(&candidateStat, sizeof(candidateStat));
        if (stat(devNode, &candidateStat) != 0)
        {
            if (errno == ENOMEM)
            {
                ret = MEMORY_FAILURE;
                break;
            }
            if (errno == EACCES || errno == EPERM)
            {
                ret = PERMISSION_DENIED;
            }
            continue;
        }
        if (!S_ISBLK(candidateStat.st_mode) || candidateStat.st_rdev != blockStat.st_rdev)
        {
            continue;
        }
        if (realpath(classEntry, sysfsPath) != M_NULLPTR)
        {
            ret = SUCCESS;
            break;
        }
        ret = linux_Discovery_Error(errno);
        break;
    }

    for (int index = 0; index < numberOfItems; ++index)
    {
        safe_free_dirent(&classList[index]);
    }
    safe_free_dirent(M_REINTERPRET_CAST(struct dirent**, &classList));
    return ret;
}

static const char* linux_Path_Basename(const char* path)
{
    const char* slash = strrchr(path, '/');
    return slash == M_NULLPTR ? path : slash + 1;
}

static int compare_Linux_Leaves(const void* first, const void* second)
{
    const char* const* firstPath  = M_REINTERPRET_CAST(const char* const*, first);
    const char* const* secondPath = M_REINTERPRET_CAST(const char* const*, second);
    return strcmp(linux_Path_Basename(*firstPath), linux_Path_Basename(*secondPath));
}

// Device Mapper, RAID, and similar drivers can stack block devices to arbitrary depth.
// Physical passthrough must reach a backing device, not stop at an intermediate mapping.
static eReturnValues resolve_Block_Topology(const char* rootPath, LinuxPathList* leaves)
{
    LinuxPathList pending;
    M_INITIALIZE_STRUCTURE(&pending, sizeof(LinuxPathList));
    LinuxPathList visited;
    M_INITIALIZE_STRUCTURE(&visited, sizeof(LinuxPathList));
    eReturnValues ret     = SUCCESS;
    eReturnValues lastError = DEVICE_INVALID;
    size_t nextPath = 0;
    ret = add_Linux_Path(&pending, rootPath);
    while (ret == SUCCESS && nextPath < pending.count)
    {
        const char* currentPath = pending.paths[nextPath++];
        DECLARE_ZERO_INIT_ARRAY(char, normalizedPath, PATH_MAX);
        DECLARE_ZERO_INIT_ARRAY(char, partitionPath, PATH_MAX);
        int   length = snprintf_err_handle(partitionPath, sizeof(partitionPath), "%s/partition", currentPath);
        if (length < 0 || length >= PATH_MAX)
        {
            ret = FAILURE;
            break;
        }

        struct stat partitionStat;
        M_INITIALIZE_STRUCTURE(&partitionStat, sizeof(partitionStat));
        if (stat(partitionPath, &partitionStat) == 0)
        {
            char* parentCopy = M_NULLPTR;
            if (0 != safe_strdup(&parentCopy, currentPath) || parentCopy == M_NULLPTR)
            {
                ret = MEMORY_FAILURE;
                break;
            }
            const char* parentPath = dirname(parentCopy);
            if (realpath(parentPath, normalizedPath) == M_NULLPTR)
            {
                lastError = linux_Discovery_Error(errno);
                safe_free(&parentCopy);
                if (lastError == MEMORY_FAILURE)
                {
                    ret = lastError;
                    break;
                }
                continue;
            }
            safe_free(&parentCopy);
            currentPath = normalizedPath;
        }
        else if (errno != ENOENT)
        {
            lastError = linux_Discovery_Error(errno);
            if (lastError == MEMORY_FAILURE)
            {
                ret = lastError;
                break;
            }
            continue;
        }

        if (linux_Path_List_Contains(&visited, currentPath))
        {
            continue;
        }
        ret = add_Linux_Path(&visited, currentPath);
        if (ret != SUCCESS)
        {
            break;
        }

        DECLARE_ZERO_INIT_ARRAY(char, slavesPath, PATH_MAX);
        length = snprintf_err_handle(slavesPath, sizeof(slavesPath), "%s/slaves", currentPath);
        if (length < 0 || length >= PATH_MAX)
        {
            ret = FAILURE;
            break;
        }
        DIR* slaves = opendir(slavesPath);
        if (slaves == M_NULLPTR)
        {
            lastError = linux_Discovery_Error(errno);
            if (lastError == MEMORY_FAILURE)
            {
                ret = lastError;
                break;
            }
            continue;
        }

        bool hasSlave = false;
        bool readComplete = false;
        for (;;)
        {
            errno = 0;
            struct dirent* entry = readdir(slaves);
            if (entry == M_NULLPTR)
            {
                if (errno != 0)
                {
                    lastError = linux_Discovery_Error(errno);
                    if (lastError == MEMORY_FAILURE)
                    {
                        ret = lastError;
                    }
                }
                else
                {
                    readComplete = true;
                }
                break;
            }
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            {
                continue;
            }
            hasSlave = true;
            DECLARE_ZERO_INIT_ARRAY(char, slaveLink, PATH_MAX);
            DECLARE_ZERO_INIT_ARRAY(char, slavePath, PATH_MAX);
            length = snprintf_err_handle(slaveLink, sizeof(slaveLink), "%s/%s", slavesPath, entry->d_name);
            if (length < 0 || length >= PATH_MAX)
            {
                lastError = FAILURE;
                continue;
            }
            if (realpath(slaveLink, slavePath) == M_NULLPTR)
            {
                lastError = linux_Discovery_Error(errno);
                if (lastError == MEMORY_FAILURE)
                {
                    ret = lastError;
                    break;
                }
                continue;
            }
            ret = add_Linux_Path(&pending, slavePath);
            if (ret != SUCCESS)
            {
                break;
            }
        }
        closedir(slaves);
        if (ret != SUCCESS)
        {
            break;
        }
        if (!hasSlave && readComplete)
        {
            ret = add_Linux_Path(leaves, currentPath);
        }
    }

    free_Linux_Path_List(&pending);
    free_Linux_Path_List(&visited);
    if (ret == SUCCESS && leaves->count > 0)
    {
        if (safe_qsort(leaves->paths, leaves->count, sizeof(char*), compare_Linux_Leaves) == 0)
        {
            return SUCCESS;
        }
        ret = FAILURE;
    }
    if (ret == SUCCESS)
    {
        ret = lastError;
    }
    free_Linux_Path_List(leaves);
    return ret;
}

static eReturnValues resolve_Block_Device_Leaves(const char* blockPath, LinuxPathList* leaves)
{
    DECLARE_ZERO_INIT_ARRAY(char, rootPath, PATH_MAX);
    eReturnValues ret = get_Block_Sysfs_Path(blockPath, rootPath, sizeof(rootPath));
    return ret == SUCCESS ? resolve_Block_Topology(rootPath, leaves) : ret;
}

// map a block handle (sd) to a generic handle (sg or bsg)
// incoming handle can be either sd, sg, or bsg type
// This depends on mapping in the file system provided by 2.6 and later.
M_PARAM_RO(1)
M_PARAM_WO(2)
M_PARAM_WO(3)
M_PARAM_WO(4)
eReturnValues map_Block_To_Generic_Handle(const char* M_NONNULL handle,
                                          char**                genericHandle,
                                          char**                blockHandle,
                                          char**                blockGenericHandle)
{
    if (genericHandle != M_NULLPTR)
    {
        *genericHandle = M_NULLPTR;
    }
    if (blockHandle != M_NULLPTR)
    {
        *blockHandle = M_NULLPTR;
    }
    if (blockGenericHandle != M_NULLPTR)
    {
        *blockGenericHandle = M_NULLPTR;
    }
    if (handle == M_NULLPTR)
    {
        return BAD_PARAMETER;
    }

    eReturnValues ret               = FAILURE;
    bool          atLeastOneMapping = false;
    struct stat   handleStat;
    M_INITIALIZE_STRUCTURE(&handleStat, sizeof(handleStat));
    bool incomingBlock = stat(handle, &handleStat) == 0 && S_ISBLK(handleStat.st_mode);

    if (incomingBlock && is_NVMe_Handle(handle))
    {
        return NOT_SUPPORTED;
    }
    else
    {
        bool incomingGeneric = false;
        DECLARE_ZERO_INIT_ARRAY(char, incomingHandleClassPath, PATH_MAX);
        if (0 != safe_strcat(incomingHandleClassPath, PATH_MAX, "/sys/class/"))
        {
            perror("Failure setting /sys/class into incomingHandleClassPath in map_Block_To_Generic_Handle");
            return MEMORY_FAILURE;
        }
        if (incomingBlock || is_Block_Device_Handle(handle))
        {
            if (0 != safe_strcat(incomingHandleClassPath, PATH_MAX, "block/"))
            {
                perror("Failure setting block into incomingHandleClassPath in map_Block_To_Generic_Handle");
                return MEMORY_FAILURE;
            }
            incomingBlock = true;
        }
        else if (is_Block_SCSI_Generic_Handle(handle))
        {
            if (0 != safe_strcat(incomingHandleClassPath, PATH_MAX, "bsg/"))
            {
                perror("Failure setting bsg into incomingHandleClassPath in map_Block_To_Generic_Handle");
                return MEMORY_FAILURE;
            }
        }
        else if (is_SCSI_Generic_Handle(handle))
        {
            if (0 != safe_strcat(incomingHandleClassPath, PATH_MAX, "scsi_generic/"))
            {
                perror("Failure setting scsi_generic into incomingHandleClassPath in map_Block_To_Generic_Handle");
                return MEMORY_FAILURE;
            }
            incomingGeneric = true;
        }
        else
        {
            return NOT_SUPPORTED;
        }

        if (incomingBlock)
        {
            eReturnValues sysfsRet = get_Block_Sysfs_Path(handle, incomingHandleClassPath, PATH_MAX);
            if (sysfsRet != SUCCESS)
            {
                return sysfsRet;
            }
        }
        // first make sure this directory exists
        struct stat inHandleStat;
        int classStatResult = stat(incomingHandleClassPath, &inHandleStat);
        if (classStatResult == 0 && S_ISDIR(inHandleStat.st_mode))
        {
            char* dupHandle = M_NULLPTR;
            if (0 != safe_strdup(&dupHandle, incomingBlock ? incomingHandleClassPath : handle) || dupHandle == M_NULLPTR)
            {
                return MEMORY_FAILURE;
            }
            const char* basehandle = basename(dupHandle);
            if (!incomingBlock && 0 != safe_strcat(incomingHandleClassPath, PATH_MAX, basehandle))
            {
                perror("Failure appending basehandle to incomingHandleClassPath in map_Block_To_Generic_Handle");
                safe_free(&dupHandle);
                return MEMORY_FAILURE;
            }
            DECLARE_ZERO_INIT_ARRAY(char, incomingDeviceLink, PATH_MAX);
            DECLARE_ZERO_INIT_ARRAY(char, incomingDevicePath, PATH_MAX);
            int  pathLength = snprintf_err_handle(incomingDeviceLink, sizeof(incomingDeviceLink), "%s/device",
                                                  incomingHandleClassPath);
            if (pathLength > 0 && pathLength < PATH_MAX && realpath(incomingDeviceLink, incomingDevicePath) != M_NULLPTR)
            {
#if defined(_DEBUG)
                printf("canonical incoming sysfs device path = %s\n", incomingDevicePath);
#endif
                // now we need to map it to a generic handle (sg...if sg not available, bsg)
                const char* scsiGenericClassPath = "/sys/class/scsi_generic/";
                const char* bsgClassPath         = "/sys/class/bsg/";
                const char* blockClassPath       = "/sys/class/block/";
                const char* scsiGenericClassName = "scsi_generic";
                const char* bsgClassName         = "bsg";
                const char* blockClassName       = "block";
                struct stat mapStat;
                bool        scanBSG   = false;
                bool        scanSG    = false;
                bool        scanBlock = false;
                if (incomingBlock)
                {
                    if (blockHandle != M_NULLPTR &&
                        0 != safe_strndup(blockHandle, basehandle, safe_strlen(basehandle)))
                    {
                        safe_free(&dupHandle);
                        return MEMORY_FAILURE;
                    }

                    // check for sg, then bsg
                    if (genericHandle != M_NULLPTR && stat(scsiGenericClassPath, &mapStat) == 0 &&
                        S_ISDIR(mapStat.st_mode))
                    {
                        scanSG = true;
                    }

                    if (blockGenericHandle != M_NULLPTR && stat(bsgClassPath, &mapStat) == 0 &&
                        S_ISDIR(mapStat.st_mode))
                    {
                        scanBSG = true;
                    }

                    if (!scanSG && !scanBSG) // could not find either sg or bsg
                    {
                        print_str("could not map to generic or block-generic class");
                        safe_free(&dupHandle);
                        return NOT_SUPPORTED;
                    }
                }
                else if (incomingGeneric)
                {
                    if (genericHandle != M_NULLPTR &&
                        0 != safe_strndup(genericHandle, basehandle, safe_strlen(basehandle)))
                    {
                        safe_free(&dupHandle);
                        return MEMORY_FAILURE;
                    }

                    // check for bsg, then block
                    if (blockGenericHandle != M_NULLPTR && stat(bsgClassPath, &mapStat) == 0 &&
                        S_ISDIR(mapStat.st_mode))
                    {
                        scanBSG = true;
                    }

                    if (blockHandle != M_NULLPTR && stat(blockClassPath, &mapStat) == 0 &&
                        S_ISDIR(mapStat.st_mode))
                    {
                        scanBlock = true;
                    }

                    if (!scanBSG && !scanBlock) // could not find either sg or block
                    {
                        print_str("could not map to block-generic or block class");
                        safe_free(&dupHandle);
                        return NOT_SUPPORTED;
                    }
                }
                else // incoming is block-generic
                {
                    if (blockGenericHandle != M_NULLPTR &&
                        0 != safe_strndup(blockGenericHandle, basehandle, safe_strlen(basehandle)))
                    {
                        safe_free(&dupHandle);
                        return MEMORY_FAILURE;
                    }

                    // check for generic and then block
                    if (genericHandle != M_NULLPTR && stat(scsiGenericClassPath, &mapStat) == 0 &&
                        S_ISDIR(mapStat.st_mode))
                    {
                        scanSG = true;
                    }

                    if (blockHandle != M_NULLPTR && stat(blockClassPath, &mapStat) == 0 &&
                        S_ISDIR(mapStat.st_mode))
                    {
                        scanBlock = true;
                    }

                    if (!scanSG && !scanBlock) // could not find either sg or block
                    {
                        print_str("could not map to generic or block class");
                        safe_free(&dupHandle);
                        return NOT_SUPPORTED;
                    }
                }

                // now we need to loop through each think in the class folder, read the link, and check if we match.
                if (scanBSG)
                {
                    eReturnValues scanRet =
                        find_Link_In_ClassPath(bsgClassPath, bsgClassName, incomingDevicePath, blockGenericHandle);
                    if (scanRet != SUCCESS)
                    {
#if defined(_DEBUG)
                        print_str("Could not find map for BSG class");
#endif
                        if (scanRet == MEMORY_FAILURE)
                        {
                            safe_free(&dupHandle);
                            return MEMORY_FAILURE;
                        }
                        if (scanRet == PERMISSION_DENIED)
                        {
                            ret = scanRet;
                        }
                    }
                    else
                        atLeastOneMapping = true;
                }

                if (scanSG)
                {
                    eReturnValues scanRet =
                        find_Link_In_ClassPath(scsiGenericClassPath, scsiGenericClassName, incomingDevicePath,
                                               genericHandle);
                    if (scanRet != SUCCESS)
                    {
#if defined(_DEBUG)
                        print_str("Could not find map for SG class");
#endif
                        if (scanRet == MEMORY_FAILURE)
                        {
                            safe_free(&dupHandle);
                            return MEMORY_FAILURE;
                        }
                        if (scanRet == PERMISSION_DENIED)
                        {
                            ret = scanRet;
                        }
                    }
                    else
                        atLeastOneMapping = true;
                }

                if (scanBlock)
                {
                    eReturnValues scanRet =
                        find_Link_In_ClassPath(blockClassPath, blockClassName, incomingDevicePath, blockHandle);
                    if (scanRet != SUCCESS)
                    {
#if defined(_DEBUG)
                        print_str("Could not find map for BLOCK class");
#endif
                        if (scanRet == MEMORY_FAILURE)
                        {
                            safe_free(&dupHandle);
                            return MEMORY_FAILURE;
                        }
                        if (scanRet == PERMISSION_DENIED)
                        {
                            ret = scanRet;
                        }
                    }
                    else
                        atLeastOneMapping = true;
                }

                if (atLeastOneMapping)
                    ret = SUCCESS;
            }
            else
            {
                eReturnValues pathRet = pathLength <= 0 || pathLength >= PATH_MAX ? FAILURE : linux_Discovery_Error(errno);
                safe_free(&dupHandle);
                return pathRet;
            }
            safe_free(&dupHandle);
        }
        else
        {
            return classStatResult < 0 ? linux_Discovery_Error(errno) : NOT_SUPPORTED;
        }
    }

    return ret;
}

// This is used to open device->os_info.fd2 which is where we will store
// a /dev/sd handle which is a block device handle for SCSI devices.
// This will do nothing on NVMe as it is not needed. - TJE
M_PARAM_RW(1)
static eReturnValues open_fd2(tDevice* M_NONNULL device)
{
    eReturnValues ret = SUCCESS;
    if (device->os_info.secondHandleValid && is_Block_Device_Handle(device->os_info.secondName) &&
        is_SCSI_Generic_Handle(get_Device_Handle_Name(device)) && !device->os_info.fd2Opened)
    {
        char*             deviceHandle = M_NULLPTR;
        ePosixHandleFlags handleFlags  = POSIX_HANDLE_FLAGS_DEFAULT;
        ret                            = posix_Resolve_Filename_Link(device->os_info.secondName, &deviceHandle);
        if (ret != SUCCESS)
        {
            free_Posix_Resolved_Filename(&deviceHandle);
            return ret;
        }

        if (device->dFlags & HANDLE_REQUIRE_EXCLUSIVE_ACCESS)
        {
            handleFlags = POSIX_HANDLE_FLAGS_REQUIRE_EXCLUSIVE;
        }
        else if (device->dFlags & HANDLE_RECOMMEND_EXCLUSIVE_ACCESS)
        {
            handleFlags = POSIX_HANDLE_FLAGS_REQUEST_EXCLUSIVE;
        }

        ret = posix_Get_Device_Handle(deviceHandle, &device->os_info.fd2, &handleFlags, 0);
        if (ret != SUCCESS)
        {
            free_Posix_Resolved_Filename(&deviceHandle);
            return ret;
        }
        free_Posix_Resolved_Filename(&deviceHandle);
        if (device->os_info.fd2 >= 0)
        {
            device->os_info.fd2Opened = true;
            device->os_info.fd2Type   = LINUX_HANDLE_TYPE_SD;
        }
        else
        {
            ret = FAILURE;
        }
    }
    return ret;
}

// This is used to open device->os_info.fd3 which is where we will store
// a /dev/sg handle which is a sg handle for SCSI devices.
// This is case where we have opened the device->os_info.fd as bsg handle and we can't send
// SG_RESET_* commands on bsg handles
M_PARAM_RW(1)
static eReturnValues open_fd3(tDevice* M_NONNULL device)
{
    eReturnValues ret = SUCCESS;
    if (device->os_info.thirdHandleValid && is_Block_SCSI_Generic_Handle(device->os_info.thirdName) &&
        is_SCSI_Generic_Handle(get_Device_Handle_Name(device)) &&
        !device->os_info.fd3Opened) // Ex. fd = /dev/bsg, and primary name is /dev/sg --> we need
                                    // fd3 to send sg_reset commands
    {
        char*             deviceHandle = M_NULLPTR;
        ePosixHandleFlags handleFlags  = POSIX_HANDLE_FLAGS_DEFAULT;
        ret                            = posix_Resolve_Filename_Link(get_Device_Handle_Name(device), &deviceHandle);
        if (ret != SUCCESS)
        {
            free_Posix_Resolved_Filename(&deviceHandle);
            return ret;
        }

        if (device->dFlags & HANDLE_REQUIRE_EXCLUSIVE_ACCESS)
        {
            handleFlags = POSIX_HANDLE_FLAGS_REQUIRE_EXCLUSIVE;
        }
        else if (device->dFlags & HANDLE_RECOMMEND_EXCLUSIVE_ACCESS)
        {
            handleFlags = POSIX_HANDLE_FLAGS_REQUEST_EXCLUSIVE;
        }

        ret = posix_Get_Device_Handle(deviceHandle, &device->os_info.fd3, &handleFlags, 0);
        if (ret != SUCCESS)
        {
            free_Posix_Resolved_Filename(&deviceHandle);
            return ret;
        }
        free_Posix_Resolved_Filename(&deviceHandle);
        if (device->os_info.fd3 >= 0)
        {
            device->os_info.fd3Opened = true;
            device->os_info.fd3Type   = LINUX_HANDLE_TYPE_SG;
        }
        else
        {
            ret = FAILURE;
        }
    }
    return ret;
}
static eReturnValues copy_Linux_Handle(const char* handle, char** outputHandle)
{
    if (handle == M_NULLPTR || outputHandle == M_NULLPTR)
    {
        return BAD_PARAMETER;
    }
    *outputHandle = M_NULLPTR;
    return safe_strdup(outputHandle, handle) == 0 ? SUCCESS : MEMORY_FAILURE;
}

static eReturnValues format_Linux_Handle(const char* directory, const char* name, char** outputHandle)
{
    if (directory == M_NULLPTR || name == M_NULLPTR || outputHandle == M_NULLPTR)
    {
        return BAD_PARAMETER;
    }
    size_t handleLength = safe_strlen(directory) + safe_strlen(name) + 2;
    *outputHandle = M_REINTERPRET_CAST(char*, safe_calloc(handleLength, sizeof(char)));
    if (*outputHandle == M_NULLPTR)
    {
        return MEMORY_FAILURE;
    }
    if (snprintf_err_handle(*outputHandle, handleLength, "%s/%s", directory, name) < 0)
    {
        safe_free(outputHandle);
        return FAILURE;
    }
    return SUCCESS;
}

static eReturnValues resolve_Incoming_To_Block_Generic_Handle(const char* M_NONNULL incomingHandle, char** outputHandle)
{
#if defined(_DEBUG)
    printf("resolve_Incoming_To_Block_Generic_Handle incomingHandle = %s\n", incomingHandle);
#endif

    *outputHandle = M_NULLPTR;
    if (is_Block_SCSI_Generic_Handle(incomingHandle))
    {
        return copy_Linux_Handle(incomingHandle, outputHandle);
    }
    char* genHandle      = M_NULLPTR;
    char* blockHandle    = M_NULLPTR;
    char* blockGenHandle = M_NULLPTR;
    eReturnValues ret = map_Block_To_Generic_Handle(incomingHandle, &genHandle, &blockHandle, &blockGenHandle);
    if (ret == SUCCESS && blockGenHandle != M_NULLPTR)
    {
        ret = format_Linux_Handle("/dev/bsg", blockGenHandle, outputHandle);
    }
    else if (ret == SUCCESS)
    {
        ret = NOT_SUPPORTED;
    }
    safe_free(&genHandle);
    safe_free(&blockHandle);
    safe_free(&blockGenHandle);
    return ret;
}

static eReturnValues resolve_Incoming_To_Generic_Handle(const char* M_NONNULL incomingHandle, char** outputHandle)
{
#if defined(_DEBUG)
    printf("resolve_Incoming_To_Generic_Handle incomingHandle = %s\n", incomingHandle);
#endif

    *outputHandle = M_NULLPTR;
    if (is_SCSI_Generic_Handle(incomingHandle))
    {
        return copy_Linux_Handle(incomingHandle, outputHandle);
    }
    char* genHandle      = M_NULLPTR;
    char* blockHandle    = M_NULLPTR;
    char* blockGenHandle = M_NULLPTR;
    eReturnValues ret = map_Block_To_Generic_Handle(incomingHandle, &genHandle, &blockHandle, &blockGenHandle);
    if (ret == SUCCESS && genHandle != M_NULLPTR)
    {
        ret = format_Linux_Handle("/dev", genHandle, outputHandle);
    }
    else if (ret == SUCCESS)
    {
        ret = NOT_SUPPORTED;
    }
    safe_free(&genHandle);
    safe_free(&blockHandle);
    safe_free(&blockGenHandle);
    return ret;
}

static eReturnValues resolve_Incoming_To_Block_Handle(const char* M_NONNULL incomingHandle, char** outputHandle)
{
#if defined(_DEBUG)
    printf("resolve_Incoming_To_Block_Handle incomingHandle = %s\n", incomingHandle);
#endif

    *outputHandle = M_NULLPTR;
    struct stat incomingStat;
    M_INITIALIZE_STRUCTURE(&incomingStat, sizeof(incomingStat));
    if (stat(incomingHandle, &incomingStat) == 0 && S_ISBLK(incomingStat.st_mode))
    {
        return copy_Linux_Handle(incomingHandle, outputHandle);
    }
    char* genHandle      = M_NULLPTR;
    char* blockHandle    = M_NULLPTR;
    char* blockGenHandle = M_NULLPTR;
    eReturnValues ret = map_Block_To_Generic_Handle(incomingHandle, &genHandle, &blockHandle, &blockGenHandle);
    if (ret == SUCCESS && blockHandle != M_NULLPTR)
    {
        ret = format_Linux_Handle("/dev", blockHandle, outputHandle);
    }
    else if (ret == SUCCESS)
    {
        ret = NOT_SUPPORTED;
    }
    safe_free(&genHandle);
    safe_free(&blockHandle);
    safe_free(&blockGenHandle);
    return ret;
}

static eReturnValues linux_Get_NVMe_Device(tDevice* M_NONNULL device, const char* deviceHandle)
{
#if !defined(DISABLE_NVME_PASSTHROUGH)
    eReturnValues ret = SUCCESS;
    // Do NVMe specific setup and enumeration
    set_Device_DriveType(device, NVME_DRIVE);
    set_Device_InterfaceType(device, NVME_INTERFACE);
    set_Device_MediaType(device, MEDIA_NVM);
    int ioctlResult = ioctl(device->os_info.fd, NVME_IOCTL_ID);
    if (ioctlResult < 0)
    {
        perror("nvme_ioctl_id");
        return FAILURE;
    }
    device->drive_info.namespaceID = C_CAST(uint32_t, ioctlResult);

    char* dupHandle = M_NULLPTR;
    if (0 != safe_strdup(&dupHandle, deviceHandle) || dupHandle == M_NULLPTR)
    {
        return MEMORY_FAILURE;
    }

    char* baseLink = basename(dupHandle);
    set_Device_Name_In_tDevice(device, deviceHandle, baseLink);
    safe_free(&dupHandle);
    return ret;
#else // DISABLE_NVME_PASSTHROUGH
#    if defined(_DEBUG)
    print_str("\nsg helper-nvmedev --  NVME Passthrough disabled, device not supported\n");
#    endif // DEBUG
    return NOT_SUPPORTED; // return not supported since NVMe-passthrough is disabled
#endif     // DISABLE_NVME_PASSTHROUGH
}

static eReturnValues linux_Get_SCSI_Device(tDevice* M_NONNULL device, const char* deviceHandle)
{
    int k = 0;
#if defined(_DEBUG)
    print_str("Getting SG SCSI address\n");
#endif
    struct sg_scsi_id hctlInfo;
    M_INITIALIZE_STRUCTURE(&hctlInfo, sizeof(struct sg_scsi_id));
    errno       = 0; // clear before calling this ioctl
    int getHctl = ioctl(device->os_info.fd, SG_GET_SCSI_ID, &hctlInfo);
    if (getHctl == 0 && hctlInfo.host_no >= 0 && hctlInfo.host_no <= UINT8_MAX &&
        hctlInfo.channel >= 0 && hctlInfo.channel <= UINT8_MAX && hctlInfo.scsi_id >= 0 &&
        hctlInfo.scsi_id <= UINT8_MAX && hctlInfo.lun >= 0 && hctlInfo.lun <= UINT8_MAX)
    {
        // print_str("Got hctlInfo\n");
        device->os_info.scsiAddressValid    = true;
        device->os_info.scsiAddress.host    = C_CAST(uint8_t, hctlInfo.host_no);
        device->os_info.scsiAddress.channel = C_CAST(uint8_t, hctlInfo.channel);
        device->os_info.scsiAddress.target  = C_CAST(uint8_t, hctlInfo.scsi_id);
        device->os_info.scsiAddress.lun     = C_CAST(uint8_t, hctlInfo.lun);
        device->drive_info.namespaceID = device->os_info.scsiAddress.lun +
                                         UINT32_C(1); // Doing this to help with USB to NVMe adapters. Luns start at
                                                      // zero, whereas namespaces start with 1, hence the plus 1.
        // also reported are per lun and per device Q-depth which might be nice to store.
        // printf("H:C:T:L = %" PRIu8 ":%" PRIu8 ":%" PRIu8 ":%" PRIu8 "\n", device->os_info.scsiAddress.host,
        // device->os_info.scsiAddress.channel, device->os_info.scsiAddress.target,
        // device->os_info.scsiAddress.lun);
    }

#if defined(_DEBUG)
    print_str("Getting SG driver version\n");
#endif
    // Check we have a valid device by trying an ioctl
    // From http://tldp.org/HOWTO/SCSI-Generic-HOWTO/pexample.html
    if (device->os_info.fdType == LINUX_HANDLE_TYPE_BSG)
    {
        device->os_info.sgDriverVersion.driverVersionValid = false;
    }
    else if ((ioctl(device->os_info.fd, SG_GET_VERSION_NUM, &k) < 0) || (k < 30000))
    {
        printf("%s: SG_GET_VERSION_NUM on %s failed version=%d\n", __FUNCTION__, deviceHandle, k);
        perror("SG_GET_VERSION_NUM");
        close(device->os_info.fd);
        device->os_info.fd = -1;
        device->os_info.fdType = LINUX_HANDLE_TYPE_UNKNOWN;
        return FAILURE;
    }
    else
    {
        // http://www.faqs.org/docs/Linux-HOWTO/SCSI-Generic-HOWTO.html#IDDRIVER
        device->os_info.sgDriverVersion.driverVersionValid = true;
        device->os_info.sgDriverVersion.majorVersion       = C_CAST(uint8_t, k / 10000);
        device->os_info.sgDriverVersion.minorVersion =
            C_CAST(uint8_t, (k - (device->os_info.sgDriverVersion.majorVersion * 10000)) / 100);
        device->os_info.sgDriverVersion.revision =
            C_CAST(uint8_t, k - (device->os_info.sgDriverVersion.majorVersion * 10000) -
                                (device->os_info.sgDriverVersion.minorVersion * 100));
    }

    // set scsi interface and scsi drive until we know otherwise
    set_Device_DriveType(device, SCSI_DRIVE);
    set_Device_InterfaceType(device, SCSI_INTERFACE);
    set_Device_MediaType(device, MEDIA_HDD);
    // now have the device information fields set
#if defined(_DEBUG)
    print_str("Setting interface, drive type, secondary handles\n");
#endif
    set_Device_Fields_From_Handle(deviceHandle, device);
    adapter_Apply_Profile(device);

#if defined(_DEBUG)
    printf("name = %s\t friendly name = %s\n2ndName = %s\t2ndFName = %s\n3rdName = %s\t3rdFName = %s\n",
           get_Device_Handle_Name(device), get_Device_Handle_Friendly_Name(device), device->os_info.secondName,
           device->os_info.secondFriendlyName, device->os_info.thirdName, device->os_info.thirdFriendlyName);
    printf("h:c:t:l = %u:%u:%u:%u\n", device->os_info.scsiAddress.host, device->os_info.scsiAddress.channel,
           device->os_info.scsiAddress.target, device->os_info.scsiAddress.lun);

    printf("SG driver version = %u.%u.%u\n", device->os_info.sgDriverVersion.majorVersion,
           device->os_info.sgDriverVersion.minorVersion, device->os_info.sgDriverVersion.revision);
#endif

    return SUCCESS;
}

static bool is_Terminal_Handle_Type(eLinuxHandleType handleType)
{
    return handleType == LINUX_HANDLE_TYPE_SD;
}

typedef eReturnValues (*resolve_fn)(const char* M_NONNULL incomingHandle, char** outputHandle);

typedef struct LinuxOpenCandidate
{
    resolve_fn       resolver;
    eLinuxHandleType handleType;
} LinuxOpenCandidate;

static const LinuxOpenCandidate candidates[] = {
#if defined(SEA_BSG_IOCTL_H)
    {resolve_Incoming_To_Block_Generic_Handle, LINUX_HANDLE_TYPE_BSG},
#endif
    {resolve_Incoming_To_Generic_Handle, LINUX_HANDLE_TYPE_SG},
    {resolve_Incoming_To_Block_Handle, LINUX_HANDLE_TYPE_SD},
    {M_NULLPTR, 0},
};

static eReturnValues try_Open_Handles(const char* M_NONNULL handleName,
                                      tDevice* M_NONNULL    device,
                                      eLinuxHandleType      handleType)
{
#if defined(_DEBUG)
    printf("try_Open_Handles handleName = %s\n", handleName);
#endif

    eReturnValues     ret         = SUCCESS;
    ePosixHandleFlags handleFlags = POSIX_HANDLE_FLAGS_DEFAULT;
    if (device->dFlags & HANDLE_REQUIRE_EXCLUSIVE_ACCESS)
    {
        handleFlags = POSIX_HANDLE_FLAGS_REQUIRE_EXCLUSIVE;
    }
    else if (device->dFlags & HANDLE_RECOMMEND_EXCLUSIVE_ACCESS)
    {
        handleFlags = POSIX_HANDLE_FLAGS_REQUEST_EXCLUSIVE;
    }

    struct stat expectedStat;
    M_INITIALIZE_STRUCTURE(&expectedStat, sizeof(expectedStat));
    if (stat(handleName, &expectedStat) != 0)
    {
        return linux_Discovery_Error(errno);
    }
    if ((handleType == LINUX_HANDLE_TYPE_SD || handleType == LINUX_HANDLE_TYPE_UNKNOWN) &&
        !S_ISBLK(expectedStat.st_mode))
    {
        return DEVICE_INVALID;
    }
    if ((handleType == LINUX_HANDLE_TYPE_SG || handleType == LINUX_HANDLE_TYPE_BSG) &&
        !S_ISCHR(expectedStat.st_mode))
    {
        return DEVICE_INVALID;
    }

    ret = posix_Get_Device_Handle(handleName, &device->os_info.fd, &handleFlags, 0);
    if (ret == SUCCESS)
    {
        struct stat openedStat;
        M_INITIALIZE_STRUCTURE(&openedStat, sizeof(openedStat));
        if (fstat(device->os_info.fd, &openedStat) != 0 || expectedStat.st_rdev != openedStat.st_rdev ||
            (S_ISBLK(expectedStat.st_mode) != S_ISBLK(openedStat.st_mode)) ||
            (S_ISCHR(expectedStat.st_mode) != S_ISCHR(openedStat.st_mode)))
        {
            close(device->os_info.fd);
            device->os_info.fd = -1;
            return DEVICE_INVALID;
        }
        device->os_info.fdType = handleType;
        const char* friendlyName = strrchr(handleName, '/');
        set_Device_Name_In_tDevice(device, handleName, friendlyName != M_NULLPTR ? friendlyName + 1 : handleName);
        if (handleFlags == POSIX_HANDLE_FLAGS_DEFAULT)
        {
            set_Device_Handle_Open_Flags(device, HANDLE_FLAGS_DEFAULT);
        }
        else
        {
            set_Device_Handle_Open_Flags(device, HANDLE_FLAGS_EXCLUSIVE);
        }
    }

#if defined(_DEBUG)
    printf("try_Open_Handles ret = %d\n", ret);
#endif

    return ret;
}

static void close_Linux_Discovery_Handles(tDevice* device)
{
    if (device->os_info.fd >= 0)
    {
        close(device->os_info.fd);
        device->os_info.fd = -1;
    }
    if (device->os_info.fd2Opened)
    {
        close(device->os_info.fd2);
        device->os_info.fd2Opened = false;
        device->os_info.fd2 = -1;
    }
    if (device->os_info.fd3Opened)
    {
        close(device->os_info.fd3);
        device->os_info.fd3Opened = false;
        device->os_info.fd3 = -1;
    }
    device->os_info.fdType = LINUX_HANDLE_TYPE_UNKNOWN;
}

static eReturnValues try_Open_Device_Candidates(const char* M_NONNULL deviceHandle, tDevice* M_NONNULL device)
{
#if defined(_DEBUG)
    printf("try_Open_Device_Candidates deviceHandle = %s\n", deviceHandle);
#endif

    eReturnValues ret = FAILURE;
    if (deviceHandle == M_NULLPTR)
    {
        return BAD_PARAMETER;
    }

    for (size_t i = 0; candidates[i].resolver != M_NULLPTR; ++i)
    {
        char* openingHandle = M_NULLPTR;

        ret = candidates[i].resolver(deviceHandle, &openingHandle);

        if (ret == MEMORY_FAILURE || ret == BAD_PARAMETER)
        {
            safe_free(&openingHandle);
            return ret;
        }
        if (ret != SUCCESS && !is_Terminal_Handle_Type(candidates[i].handleType))
        {
            // free the handle
            safe_free(&openingHandle);

            continue;
        }
        else if (ret == SUCCESS)
        {
            ret = try_Open_Handles(openingHandle, device, candidates[i].handleType);

            if ((ret == PERMISSION_DENIED || ret == DEVICE_INVALID) &&
                !is_Terminal_Handle_Type(candidates[i].handleType))
            {
                // free the handle
                safe_free(&openingHandle);

                // if get the PERMISSION_DENIED error, we continue trying other candidates
                continue;
            }
            else
            {
                // free the handle
                safe_free(&openingHandle);

                // either we are able to get the device open successfully or we have encountered other error
                //  in both cases we break out of the loop
                break;
            }
        }

        safe_free(&openingHandle);
    }

#if defined(_DEBUG)
    printf("try_Open_Device_Candidates ret = %d\n", ret);
#endif

    return ret;
}

M_NONNULL_PARAM_LIST(1, 2)
M_NULL_TERM_STRING(2)
M_PARAM_RO(2)
M_PARAM_RW(1)
static eReturnValues set_Drive_Details_With_Handle(tDevice* M_NONNULL device, const char* M_NONNULL deviceHandle)
{
#if defined(_DEBUG)
    printf("set_Drive_Details_With_Handle deviceHandle = %s\n", deviceHandle);
#endif

    if (device->os_info.fd < 0)
    {
        return UNKNOWN;
    }

    eReturnValues ret = SUCCESS;

    // set the OS Type
    device->os_info.osType = OS_LINUX;
    set_Device_IO_Minimum_Alignment(device, get_System_Pagesize());

    // Adding support for different device discovery options.
    if (M_Byte0(device->dFlags) == OPEN_HANDLE_ONLY)
    {
        if (is_NVMe_Handle(deviceHandle))
        {
            set_Device_DriveType(device, NVME_DRIVE);
            set_Device_InterfaceType(device, NVME_INTERFACE);
            set_Device_MediaType(device, MEDIA_NVM);
        }
        else
        {
            set_Device_DriveType(device, SCSI_DRIVE);
            set_Device_InterfaceType(device, SCSI_INTERFACE);
            set_Device_MediaType(device, MEDIA_HDD);
        }
        set_Device_Fields_From_Handle(deviceHandle, device);
        adapter_Apply_Profile(device);
        set_Device_Partition_Info(&device->os_info.fileSystemInfo, device->os_info.secondHandleValid
                                                                       ? device->os_info.secondName
                                                                       : get_Device_Handle_Name(device));
        return ret;
    }

    // Add support for other flags.
    if (is_NVMe_Handle(deviceHandle))
    {
        ret = linux_Get_NVMe_Device(device, deviceHandle);
    }
    else // not an NVMe handle
    {
        ret = linux_Get_SCSI_Device(device, deviceHandle);
    }

    if (ret == SUCCESS)
    {
        set_Device_Partition_Info(&device->os_info.fileSystemInfo, device->os_info.secondHandleValid
                                                                       ? device->os_info.secondName
                                                                       : get_Device_Handle_Name(device));

        ret = fill_Drive_Info_Data(device);
    }

#if defined(_DEBUG)
    print_str("\nsg helper\n");
    printf("Drive type: %d\n", get_Device_DriveType(device));
    printf("Interface type: %d\n", get_Device_InterfaceType(device));
    printf("Media type: %d\n", get_Device_MediaType(device));
#endif

#if defined(_DEBUG)
    printf("set_Drive_Details_With_Handle ret = %d, deviceHandle = %s\n", ret, deviceHandle);
#endif

    return ret;
}

M_NONNULL_PARAM_LIST(1, 2)
M_NULL_TERM_STRING(1)
M_PARAM_RO(1)
M_PARAM_RW(2)
static eReturnValues get_Lin_Device(const char* filename, tDevice* M_NONNULL device)
{
    device->os_info.fd = -1;
    device->os_info.fd2 = -1;
    device->os_info.fd3 = -1;
    device->os_info.fd2Opened = false;
    device->os_info.fd3Opened = false;
    char*         deviceHandle   = M_REINTERPRET_CAST(char*, safe_calloc(PATH_MAX, sizeof(char)));
    char*         selectedHandle = M_NULLPTR;
    bool          selectedHandleOwned = false;
    LinuxPathList leaves;
    M_INITIALIZE_STRUCTURE(&leaves, sizeof(LinuxPathList));
    eReturnValues ret = SUCCESS;
#if defined(_DEBUG)
    printf("%s: Getting device for %s\n", __FUNCTION__, filename);
#endif

    if (deviceHandle == M_NULLPTR)
    {
        return MEMORY_FAILURE;
    }
    if (realpath(filename, deviceHandle) == M_NULLPTR)
    {
        int pathError = errno;
        safe_free(&deviceHandle);
        return linux_Discovery_Error(pathError);
    }

    struct stat incomingStat;
    M_INITIALIZE_STRUCTURE(&incomingStat, sizeof(incomingStat));
    if (stat(deviceHandle, &incomingStat) != 0)
    {
        ret = linux_Discovery_Error(errno);
    }
    else if (S_ISBLK(incomingStat.st_mode))
    {
        ret = resolve_Block_Device_Leaves(deviceHandle, &leaves);
        if (ret == SUCCESS)
        {
            tDevice* initialState = M_REINTERPRET_CAST(tDevice*, safe_malloc(sizeof(tDevice)));
            if (initialState == M_NULLPTR)
            {
                free_Linux_Path_List(&leaves);
                safe_free(&deviceHandle);
                return MEMORY_FAILURE;
            }
            M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(initialState, sizeof(tDevice), device, sizeof(tDevice)),
                                     "Copying identical device structures");
            ret = DEVICE_INVALID;
            for (size_t index = 0; index < leaves.count; ++index)
            {
                const char* leafName = linux_Path_Basename(leaves.paths[index]);
                ret = format_Linux_Handle("/dev", leafName, &selectedHandle);
                if (ret != SUCCESS)
                {
                    break;
                }
                selectedHandleOwned = true;

                DECLARE_ZERO_INIT_ARRAY(char, selectedSysfsPath, PATH_MAX);
                ret = get_Block_Sysfs_Path(selectedHandle, selectedSysfsPath, sizeof(selectedSysfsPath));
                if (ret == SUCCESS && strcmp(selectedSysfsPath, leaves.paths[index]) != 0)
                {
                    ret = DEVICE_INVALID;
                }
                if (ret == SUCCESS && is_NVMe_Handle(selectedHandle))
                {
                    ret = try_Open_Handles(selectedHandle, device, LINUX_HANDLE_TYPE_UNKNOWN);
                }
                else if (ret == SUCCESS)
                {
                    ret = try_Open_Device_Candidates(selectedHandle, device);
                }

                if (ret == SUCCESS)
                {
                    ret = set_Drive_Details_With_Handle(device, selectedHandle);
                }
                if (ret == SUCCESS)
                {
                    break;
                }
                close_Linux_Discovery_Handles(device);
                M_IGNORE_SAFE_ERRNO_CALL(safe_memcpy(device, sizeof(tDevice), initialState, sizeof(tDevice)),
                                         "Restoring caller device settings before trying another leaf");
                safe_free(&selectedHandle);
                selectedHandleOwned = false;
                if (ret == MEMORY_FAILURE || ret == BAD_PARAMETER || ret == DEVICE_BUSY)
                {
                    break;
                }
            }
            safe_free_core(M_REINTERPRET_CAST(void**, &initialState));
        }
    }
    else if (S_ISCHR(incomingStat.st_mode) &&
             (is_SCSI_Generic_Handle(deviceHandle) || is_Block_SCSI_Generic_Handle(deviceHandle)))
    {
        selectedHandle = deviceHandle;
        ret = try_Open_Handles(selectedHandle, device,
                               is_Block_SCSI_Generic_Handle(deviceHandle) ? LINUX_HANDLE_TYPE_BSG
                                                                          : LINUX_HANDLE_TYPE_SG);
    }
    else
    {
        selectedHandle = deviceHandle;
        ret = try_Open_Device_Candidates(deviceHandle, device);
    }

    if (ret == SUCCESS && !S_ISBLK(incomingStat.st_mode))
    {
        ret = set_Drive_Details_With_Handle(device, selectedHandle);
    }
    if (ret != SUCCESS && !S_ISBLK(incomingStat.st_mode))
    {
        close_Linux_Discovery_Handles(device);
    }

    if (selectedHandleOwned)
    {
        safe_free(&selectedHandle);
    }
    free_Linux_Path_List(&leaves);
    safe_free(&deviceHandle);
    return ret;
}

M_PARAM_RW(2)
OPENSEA_TRANSPORT_API eReturnValues get_Device(const char* M_NONNULL filename, tDevice* M_NONNULL device)
{
#if defined(ENABLE_CISS)
    if (is_Supported_ciss_Dev(filename))
    {
        return get_CISS_RAID_Device(filename, device);
    }
#endif // ENABLE_CISS
    return get_Lin_Device(filename, device);
}

// http://www.tldp.org/HOWTO/SCSI-Generic-HOWTO/scsi_reset.html
// sgResetType should be one of the values from the link above...so bus or device...controller will work but that
// shouldn't be done ever.
M_FILE_DESCRIPTOR(1)
static eReturnValues sg_reset(int fd, int resetType)
{
    eReturnValues ret = UNKNOWN;

    int ioctlResult = ioctl(fd, SG_SCSI_RESET, &resetType);

    if (ioctlResult < 0)
    {
#if defined(_DEBUG)
        printf("Reset failure! errorcode: %d, errno: %d\n", ret, errno);
        print_Errno_To_Screen(errno);
#endif
        if (errno == EAFNOSUPPORT)
        {
            ret = OS_COMMAND_NOT_AVAILABLE;
        }
        else
        {
            ret = OS_COMMAND_BLOCKED;
        }
    }
    else
    {
        // poll for reset completion
#if defined(_DEBUG)
        print_str("Reset in progress, polling for completion!\n");
#endif
        resetType = SG_SCSI_RESET_NOTHING;
        while (errno == EBUSY)
        {
            ioctlResult = ioctl(fd, SG_SCSI_RESET, &resetType);
        }
        ret = SUCCESS;
        // print_str("Reset Success!\n");
    }
    return ret;
}

OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Device_Reset(const tDevice* M_NONNULL device)
{
    int* fdToRescan = M_CONST_CAST(int*, &device->os_info.fd);
    // If 3rd name is valid, meaning we have opened the BSG handle, and we can't call SG_SCSI_RESET
    // Fallback is to open sg handle, which could be opened via primary name
    if (device->os_info.thirdHandleValid && is_Block_SCSI_Generic_Handle(device->os_info.thirdName) &&
        is_SCSI_Generic_Handle(get_Device_Handle_Name(device)))
    {
        // First open the handle
        if (SUCCESS == open_fd3(M_CONST_CAST(tDevice*, device)))
        {
#if defined(_DEBUG)
            printf("using fd3: %s\n", get_Device_Handle_Name(device));
#endif
            fdToRescan = M_CONST_CAST(int*, &device->os_info.fd3);
        }
    }

    return sg_reset(*fdToRescan, SG_SCSI_RESET_DEVICE);
}

OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Bus_Reset(const tDevice* M_NONNULL device)
{
    int* fdToRescan = M_CONST_CAST(int*, &device->os_info.fd);
    // If 3rd name is valid, meaning we have opened the BSG handle, and we can't call SG_SCSI_RESET
    // Fallback is to open sg handle, which could be opened via primary name
    if (device->os_info.thirdHandleValid && is_Block_SCSI_Generic_Handle(device->os_info.thirdName) &&
        is_SCSI_Generic_Handle(get_Device_Handle_Name(device)))
    {
        // First open the handle
        if (SUCCESS == open_fd3(M_CONST_CAST(tDevice*, device)))
        {
#if defined(_DEBUG)
            printf("using fd3: %s\n", get_Device_Handle_Name(device));
#endif
            fdToRescan = M_CONST_CAST(int*, &device->os_info.fd3);
        }
    }

    return sg_reset(*fdToRescan, SG_SCSI_RESET_BUS);
}

OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Controller_Reset(const tDevice* M_NONNULL device)
{
    int* fdToRescan = M_CONST_CAST(int*, &device->os_info.fd);
    // If 3rd name is valid, meaning we have opened the BSG handle, and we can't call SG_SCSI_RESET
    // Fallback is to open sg handle, which could be opened via primary name
    if (device->os_info.thirdHandleValid && is_Block_SCSI_Generic_Handle(device->os_info.thirdName) &&
        is_SCSI_Generic_Handle(get_Device_Handle_Name(device)))
    {
        // First open the handle
        if (SUCCESS == open_fd3(M_CONST_CAST(tDevice*, device)))
        {
#if defined(_DEBUG)
            printf("using fd3: %s\n", get_Device_Handle_Name(device));
#endif
            fdToRescan = M_CONST_CAST(int*, &device->os_info.fd3);
        }
    }

    return sg_reset(*fdToRescan, SG_SCSI_RESET_HOST);
}

M_PARAM_RW(1) eReturnValues send_IO(ScsiIoCtx* M_NONNULL scsiIoCtx)
{
    eReturnValues ret = FAILURE;
#ifdef _DEBUG
    printf("-->%s \n", __FUNCTION__);
#endif
    switch (get_Device_InterfaceType(scsiIoCtx->device))
    {
    case NVME_INTERFACE:
        return sntl_Translate_SCSI_Command(scsiIoCtx->device, scsiIoCtx);
        // USB, ATA, and SCSI interface all use sg, so just issue an SG IO.
    case SCSI_INTERFACE:
    case IDE_INTERFACE:
    case USB_INTERFACE:
    case IEEE_1394_INTERFACE:
        ret = send_sg_io(scsiIoCtx);
        break;
    case RAID_INTERFACE:
        if (scsiIoCtx->device->issue_io != M_NULLPTR)
        {
            ret = scsiIoCtx->device->issue_io(scsiIoCtx);
        }
        else
        {
            print_tDevice_Verbose_String(scsiIoCtx->device, VERBOSITY_QUIET,
                                         "No Raid PassThrough IO Routine present for this device\n");
        }
        break;
    default:
        print_tDevice_Verbose_Formatted_String(scsiIoCtx->device, VERBOSITY_QUIET,
                                               "Target Device does not have a valid interface %d\n",
                                               get_Device_InterfaceType(scsiIoCtx->device));
        break;
    }
#ifdef _DEBUG
    printf("<--%s (%d)\n", __FUNCTION__, ret);
#endif

    if (scsiIoCtx->device->delay_io)
    {
        delay_Milliseconds(scsiIoCtx->device->delay_io);
        print_tDevice_Verbose_Formatted_String(scsiIoCtx->device, VERBOSITY_COMMAND_NAMES,
                                               "Delaying between commands %d seconds to reduce IO impact",
                                               scsiIoCtx->device->delay_io);
    }

    return ret;
}

// Helper function to print SG IO direct/indirect/mixed type information
static void print_sgv3_io_direct_type_info(const tDevice* M_NONNULL device, sg_io_hdr_t* M_NONNULL io_hdr)
{
    switch (io_hdr->info & SG_INFO_DIRECT_IO_MASK)
    {
    case SG_INFO_INDIRECT_IO:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SG IO Issued as Indirect IO\n");
        break;
    case SG_INFO_DIRECT_IO:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SG IO Issued as Direct IO\n");
        break;
    case SG_INFO_MIXED_IO:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SG IO Issued as Mixed IO\n");
        break;
    default:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SG IO Issued as Unknown IO type\n");
        break;
    }
}

// Helper function to print SG IO masked status (SCSI device status)
// Returns modified ret value if sense data unavailable
static eReturnValues print_sgv3_io_masked_status(const tDevice* M_NONNULL device,
                                                 sg_io_hdr_t* M_NONNULL   io_hdr,
                                                 eReturnValues            ret)
{
    if (io_hdr->masked_status == 0)
        return ret;

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "SG Masked Status = %02" PRIX8 "h",
                                           io_hdr->masked_status);
    switch (io_hdr->masked_status)
    {
    case GOOD:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Good\n");
        break;
    case CHECK_CONDITION:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Check Condition\n");
        break;
    case CONDITION_GOOD:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Condition Good\n");
        break;
    case BUSY:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Busy\n");
        break;
    case INTERMEDIATE_GOOD:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Intermediate Good\n");
        break;
    case INTERMEDIATE_C_GOOD:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Intermediate C Good\n");
        break;
    case RESERVATION_CONFLICT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Reservation Conflict\n");
        break;
    case COMMAND_TERMINATED:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Command Terminated\n");
        break;
    case QUEUE_FULL:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Queue Full\n");
        break;
#if defined(TASK_ABORTED)
    case TASK_ABORTED:
#else
    case 0x20:
#endif
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Task Aborted\n");
        break;
    default:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Unknown Masked Status\n");
        break;
    }

    // If no sense data available, set error status
    if (io_hdr->sb_len_wr == 0)
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                     "\t(Masked Status) Sense data not available, assuming OS_PASSTHROUGH_FAILURE\n");
        ret = OS_PASSTHROUGH_FAILURE;
    }

    return ret;
}

// Helper function to print SG IO message status
static void print_sgv3_io_message_status(const tDevice* M_NONNULL device, sg_io_hdr_t* M_NONNULL io_hdr)
{
    if (io_hdr->msg_status == 0)
        return;

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Message Status = %hhu",
                                           io_hdr->msg_status);
}

// Helper function to print SG IO host status (SCSI adapter/bus status)
// Returns modified ret value if sense data unavailable or special cases
static eReturnValues print_sgv3_io_host_status(const tDevice* M_NONNULL device,
                                               sg_io_hdr_t* M_NONNULL   io_hdr,
                                               ScsiIoCtx* M_NONNULL     scsiIoCtx,
                                               eReturnValues            ret)
{
    if (io_hdr->host_status == 0)
        return ret;

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "SG Host Status = %02" PRIX16 "h",
                                           io_hdr->host_status);
    switch (io_hdr->host_status)
    {
    case OPENSEA_SG_ERR_DID_OK:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - No Error\n");
        break;
    case OPENSEA_SG_ERR_DID_NO_CONNECT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Could Not Connect\n");
        break;
    case OPENSEA_SG_ERR_DID_BUS_BUSY:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Bus Busy\n");
        break;
    case OPENSEA_SG_ERR_DID_TIME_OUT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Timed Out\n");
        break;
    case OPENSEA_SG_ERR_DID_BAD_TARGET:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Bad Target Device\n");
        break;
    case OPENSEA_SG_ERR_DID_ABORT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Abort\n");
        break;
    case OPENSEA_SG_ERR_DID_PARITY:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Parity Error\n");
        break;
    case OPENSEA_SG_ERR_DID_ERROR:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Internal Adapter Error\n");
        break;
    case OPENSEA_SG_ERR_DID_RESET:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - SCSI Bus/Device Has Been Reset\n");
        break;
    case OPENSEA_SG_ERR_DID_BAD_INTR:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Bad Interrupt\n");
        break;
    case OPENSEA_SG_ERR_DID_PASSTHROUGH:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Forced Passthrough Past Mid-Layer\n");
        break;
    case OPENSEA_SG_ERR_DID_SOFT_ERROR:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Soft Error, Retry?\n");
        break;
    default:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Unknown Host Status\n");
        break;
    }

    if (io_hdr->sb_len_wr == 0)
    {
        // Special case for MegaRAID controllers that block certain commands
        if (io_hdr->host_status == OPENSEA_SG_ERR_DID_ERROR &&
            (scsiIoCtx->cdb[CDB_OPERATION_CODE] == SECURITY_PROTOCOL_IN ||
             scsiIoCtx->cdb[CDB_OPERATION_CODE] == SECURITY_PROTOCOL_OUT))
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                         "\tSpecial Case: Security Protocol Command Blocked\n");
            ret = OS_COMMAND_BLOCKED;
        }
        else
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                         "\t(Host Status) Sense data not available, assuming OS_PASSTHROUGH_FAILURE\n");
            ret = OS_PASSTHROUGH_FAILURE;
        }
    }

    return ret;
}

// Helper function to print SG IO driver status (Linux SCSI driver status)
// Returns modified ret value if sense data unavailable
static eReturnValues print_sgv3_io_driver_status(const tDevice* M_NONNULL device,
                                                 sg_io_hdr_t* M_NONNULL   io_hdr,
                                                 eReturnValues            ret)
{
    if (io_hdr->driver_status == 0)
        return ret;

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "SG Driver Status = %02" PRIX16 "h",
                                           io_hdr->driver_status);
    switch (io_hdr->driver_status & OPENSEA_SG_ERR_DRIVER_MASK)
    {
    case OPENSEA_SG_ERR_DRIVER_OK:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver OK");
        break;
    case OPENSEA_SG_ERR_DRIVER_BUSY:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Busy");
        break;
    case OPENSEA_SG_ERR_DRIVER_SOFT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Soft Error");
        break;
    case OPENSEA_SG_ERR_DRIVER_MEDIA:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Media Error");
        break;
    case OPENSEA_SG_ERR_DRIVER_ERROR:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Error");
        break;
    case OPENSEA_SG_ERR_DRIVER_INVALID:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Invalid");
        break;
    case OPENSEA_SG_ERR_DRIVER_TIMEOUT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Timeout");
        break;
    case OPENSEA_SG_ERR_DRIVER_HARD:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Hard Error");
        break;
    case OPENSEA_SG_ERR_DRIVER_SENSE:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Sense Data Available");
        break;
    default:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Unknown Driver Error");
        break;
    }

    // Error suggestions
    switch (io_hdr->driver_status & OPENSEA_SG_ERR_SUGGEST_MASK)
    {
    case OPENSEA_SG_ERR_SUGGEST_NONE:
        break; // no suggestions
    case OPENSEA_SG_ERR_SUGGEST_RETRY:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Suggest Retry");
        break;
    case OPENSEA_SG_ERR_SUGGEST_ABORT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Suggest Abort");
        break;
    case OPENSEA_SG_ERR_SUGGEST_REMAP:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Suggest Remap");
        break;
    case OPENSEA_SG_ERR_SUGGEST_DIE:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Suggest Die");
        break;
    case OPENSEA_SG_ERR_SUGGEST_SENSE:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Suggest Sense");
        break;
    default:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Unknown suggestion");
        break;
    }
    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n");

    if (io_hdr->sb_len_wr == 0)
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                     "\t(Driver Status) Sense data not available, assuming OS_PASSTHROUGH_FAILURE\n");
        ret = OS_PASSTHROUGH_FAILURE;
    }

    return ret;
}

// Main helper: Print all SG_IOv3 diagnostic information with device-aware verbosity
static eReturnValues print_tDevice_Verbose_SGIOv3_Info(const tDevice* M_NONNULL device,
                                                       sg_io_hdr_t* M_NONNULL   io_hdr,
                                                       ScsiIoCtx* M_NONNULL     scsiIoCtx,
                                                       eReturnValues            ret)
{
    print_sgv3_io_direct_type_info(device, io_hdr);

    if ((io_hdr->info & SG_INFO_OK_MASK) != SG_INFO_OK)
    {
        ret = print_sgv3_io_masked_status(device, io_hdr, ret);
        print_sgv3_io_message_status(device, io_hdr);
        ret = print_sgv3_io_host_status(device, io_hdr, scsiIoCtx, ret);
        ret = print_sgv3_io_driver_status(device, io_hdr, ret);
    }

    return ret;
}

#if defined(SEA_BSG_IOCTL_H)
// Helper function to print SG IO direct/indirect/mixed type information
static void print_sgv4_io_direct_type_info(const tDevice* M_NONNULL device, struct sg_io_v4* M_NONNULL io_hdr)
{
    switch (io_hdr->info & SG_INFO_DIRECT_IO_MASK)
    {
    case SG_INFO_INDIRECT_IO:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SG IO Issued as Indirect IO\n");
        break;
    case SG_INFO_DIRECT_IO:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SG IO Issued as Direct IO\n");
        break;
    case SG_INFO_MIXED_IO:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SG IO Issued as Mixed IO\n");
        break;
    default:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "SG IO Issued as Unknown IO type\n");
        break;
    }
}

// Helper function to print SG IO device status
// Returns modified ret value if sense data unavailable
static eReturnValues print_sgv4_io_device_status(const tDevice* M_NONNULL   device,
                                                 struct sg_io_v4* M_NONNULL io_hdr,
                                                 eReturnValues              ret)
{
    if (io_hdr->device_status == 0)
        return ret;

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "SG Device Status = %02" PRIX8 "h",
                                           io_hdr->device_status);
    switch (io_hdr->device_status)
    {
    case GOOD:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Good\n");
        break;
    case CHECK_CONDITION:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Check Condition\n");
        break;
    case CONDITION_GOOD:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Condition Good\n");
        break;
    case BUSY:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Busy\n");
        break;
    case INTERMEDIATE_GOOD:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Intermediate Good\n");
        break;
    case INTERMEDIATE_C_GOOD:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Intermediate C Good\n");
        break;
    case RESERVATION_CONFLICT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Reservation Conflict\n");
        break;
    case COMMAND_TERMINATED:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Command Terminated\n");
        break;
    case QUEUE_FULL:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Queue Full\n");
        break;
#    if defined(TASK_ABORTED)
    case TASK_ABORTED:
#    else
    case 0x20:
#    endif
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Task Aborted\n");
        break;
    default:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Unknown Masked Status\n");
        break;
    }

    // If no sense data available, set error status
    if (io_hdr->response_len == 0)
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                     "\t(Device Status) Sense data not available, assuming OS_PASSTHROUGH_FAILURE\n");
        ret = OS_PASSTHROUGH_FAILURE;
    }

    return ret;
}

// Helper function to print SG IO transport status (SCSI adapter/bus status)
// Returns modified ret value if sense data unavailable or special cases
static eReturnValues print_sgv4_io_transport_status(const tDevice* M_NONNULL   device,
                                                    struct sg_io_v4* M_NONNULL io_hdr,
                                                    ScsiIoCtx* M_NONNULL       scsiIoCtx,
                                                    eReturnValues              ret)
{
    if (io_hdr->transport_status == 0)
        return ret;

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "SG Transport Status = %02" PRIX16 "h",
                                           io_hdr->transport_status);
    switch (io_hdr->transport_status)
    {
    case OPENSEA_SG_ERR_DID_OK:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - No Error\n");
        break;
    case OPENSEA_SG_ERR_DID_NO_CONNECT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Could Not Connect\n");
        break;
    case OPENSEA_SG_ERR_DID_BUS_BUSY:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Bus Busy\n");
        break;
    case OPENSEA_SG_ERR_DID_TIME_OUT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Timed Out\n");
        break;
    case OPENSEA_SG_ERR_DID_BAD_TARGET:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Bad Target Device\n");
        break;
    case OPENSEA_SG_ERR_DID_ABORT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Abort\n");
        break;
    case OPENSEA_SG_ERR_DID_PARITY:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Parity Error\n");
        break;
    case OPENSEA_SG_ERR_DID_ERROR:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Internal Adapter Error\n");
        break;
    case OPENSEA_SG_ERR_DID_RESET:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - SCSI Bus/Device Has Been Reset\n");
        break;
    case OPENSEA_SG_ERR_DID_BAD_INTR:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Bad Interrupt\n");
        break;
    case OPENSEA_SG_ERR_DID_PASSTHROUGH:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Forced Passthrough Past Mid-Layer\n");
        break;
    case OPENSEA_SG_ERR_DID_SOFT_ERROR:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Soft Error, Retry?\n");
        break;
    default:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Unknown Host Status\n");
        break;
    }

    if (io_hdr->response_len == 0)
    {
        // Special case for MegaRAID controllers that block certain commands
        if (io_hdr->transport_status == OPENSEA_SG_ERR_DID_ERROR &&
            (scsiIoCtx->cdb[CDB_OPERATION_CODE] == SECURITY_PROTOCOL_IN ||
             scsiIoCtx->cdb[CDB_OPERATION_CODE] == SECURITY_PROTOCOL_OUT))
        {
            print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                         "\tSpecial Case: Security Protocol Command Blocked\n");
            ret = OS_COMMAND_BLOCKED;
        }
        else
        {
            print_tDevice_Verbose_String(
                device, VERBOSITY_COMMAND_VERBOSE,
                "\t(Transport Status) Sense data not available, assuming OS_PASSTHROUGH_FAILURE\n");
            ret = OS_PASSTHROUGH_FAILURE;
        }
    }

    return ret;
}

// Helper function to print SG IO driver status (Linux SCSI driver status)
// Returns modified ret value if sense data unavailable
static eReturnValues print_sgv4_io_driver_status(const tDevice* M_NONNULL   device,
                                                 struct sg_io_v4* M_NONNULL io_hdr,
                                                 eReturnValues              ret)
{
    if (io_hdr->driver_status == 0)
        return ret;

    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "SG Driver Status = %02" PRIX16 "h",
                                           io_hdr->driver_status);
    switch (io_hdr->driver_status & OPENSEA_SG_ERR_DRIVER_MASK)
    {
    case OPENSEA_SG_ERR_DRIVER_OK:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver OK");
        break;
    case OPENSEA_SG_ERR_DRIVER_BUSY:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Busy");
        break;
    case OPENSEA_SG_ERR_DRIVER_SOFT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Soft Error");
        break;
    case OPENSEA_SG_ERR_DRIVER_MEDIA:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Media Error");
        break;
    case OPENSEA_SG_ERR_DRIVER_ERROR:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Error");
        break;
    case OPENSEA_SG_ERR_DRIVER_INVALID:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Invalid");
        break;
    case OPENSEA_SG_ERR_DRIVER_TIMEOUT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Timeout");
        break;
    case OPENSEA_SG_ERR_DRIVER_HARD:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Hard Error");
        break;
    case OPENSEA_SG_ERR_DRIVER_SENSE:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Driver Sense Data Available");
        break;
    default:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Unknown Driver Error");
        break;
    }

    // Error suggestions
    switch (io_hdr->driver_status & OPENSEA_SG_ERR_SUGGEST_MASK)
    {
    case OPENSEA_SG_ERR_SUGGEST_NONE:
        break; // no suggestions
    case OPENSEA_SG_ERR_SUGGEST_RETRY:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Suggest Retry");
        break;
    case OPENSEA_SG_ERR_SUGGEST_ABORT:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Suggest Abort");
        break;
    case OPENSEA_SG_ERR_SUGGEST_REMAP:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Suggest Remap");
        break;
    case OPENSEA_SG_ERR_SUGGEST_DIE:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Suggest Die");
        break;
    case OPENSEA_SG_ERR_SUGGEST_SENSE:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Suggest Sense");
        break;
    default:
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, " - Unknown suggestion");
        break;
    }
    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE, "\n");

    if (io_hdr->response_len == 0)
    {
        print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_VERBOSE,
                                     "\t(Driver Status) Sense data not available, assuming OS_PASSTHROUGH_FAILURE\n");
        ret = OS_PASSTHROUGH_FAILURE;
    }

    return ret;
}

// Main helper: Print all SG_IOv4 diagnostic information with device-aware verbosity
static eReturnValues print_tDevice_Verbose_SGIOv4_Info(const tDevice* M_NONNULL   device,
                                                       struct sg_io_v4* M_NONNULL io_hdr,
                                                       ScsiIoCtx* M_NONNULL       scsiIoCtx,
                                                       eReturnValues              ret)
{
    print_sgv4_io_direct_type_info(device, io_hdr);

    if ((io_hdr->info & SG_INFO_OK_MASK) != SG_INFO_OK)
    {
        ret = print_sgv4_io_device_status(device, io_hdr, ret);
        ret = print_sgv4_io_transport_status(device, io_hdr, scsiIoCtx, ret);
        ret = print_sgv4_io_driver_status(device, io_hdr, ret);
    }

    return ret;
}

static eReturnValues send_sg_io_v4(ScsiIoCtx* M_NONNULL scsiIoCtx)
{
    struct sg_io_v4 io_hdr;
    uint8_t*        localSenseBuffer = M_NULLPTR;
    eReturnValues   ret              = SUCCESS;
    DECLARE_SEATIMER(commandTimer);
#    ifdef _DEBUG
    printf("-->%s \n", __FUNCTION__);
#    endif

    // safe_memset(&io_hdr, sizeof(struct sg_io_v4), 0, sizeof(struct sg_io_v4));
    M_INITIALIZE_STRUCTURE(&io_hdr, sizeof(struct sg_io_v4));

    print_tDevice_Verbose_String(scsiIoCtx->device, VERBOSITY_BUFFERS, "Sending command with send_sg_io_v4\n");

    io_hdr.guard       = 'Q';
    io_hdr.protocol    = BSG_PROTOCOL_SCSI;
    io_hdr.subprotocol = BSG_SUB_PROTOCOL_SCSI_CMD;

    io_hdr.request_len = scsiIoCtx->cdbLength;
    io_hdr.request     = M_STATIC_CAST(uint64_t, M_STATIC_CAST(uintptr_t, scsiIoCtx->cdb));

    // Use user's sense or local?
    if ((scsiIoCtx->senseDataSize) && (scsiIoCtx->psense != M_NULLPTR))
    {
        io_hdr.max_response_len = scsiIoCtx->senseDataSize;
        io_hdr.response         = M_STATIC_CAST(uint64_t, M_STATIC_CAST(uintptr_t, scsiIoCtx->psense));
    }
    else
    {
        localSenseBuffer =
            M_REINTERPRET_CAST(uint8_t*, safe_calloc_aligned(SPC3_SENSE_LEN, sizeof(uint8_t),
                                                             scsiIoCtx->device->os_info.minimumAlignment));
        if (!localSenseBuffer)
        {
            return MEMORY_FAILURE;
        }
        io_hdr.max_response_len = SPC3_SENSE_LEN;
        io_hdr.response         = M_STATIC_CAST(uint64_t, M_STATIC_CAST(uintptr_t, localSenseBuffer));
    }

    switch (scsiIoCtx->direction)
    {
    case XFER_NO_DATA:
        break;
    case XFER_DATA_IN:
        io_hdr.din_xfer_len = scsiIoCtx->dataLength;
        io_hdr.din_xferp    = M_STATIC_CAST(uint64_t, M_STATIC_CAST(uintptr_t, scsiIoCtx->pdata));
        break;
    case XFER_DATA_OUT:
        io_hdr.dout_xfer_len = scsiIoCtx->dataLength;
        io_hdr.dout_xferp    = M_STATIC_CAST(uint64_t, M_STATIC_CAST(uintptr_t, scsiIoCtx->pdata));
        break;
    case XFER_DATA_IN_OUT:
    case XFER_DATA_OUT_IN:
        // v4 supports bidirectional: set both din and dout
        io_hdr.din_xfer_len  = scsiIoCtx->dataLength;
        io_hdr.din_xferp     = M_STATIC_CAST(uint64_t, M_STATIC_CAST(uintptr_t, scsiIoCtx->pdata));
        io_hdr.dout_xfer_len = scsiIoCtx->dataLength;
        io_hdr.dout_xferp    = M_STATIC_CAST(uint64_t, M_STATIC_CAST(uintptr_t, scsiIoCtx->pdata));
        break;
    default:
        print_tDevice_Verbose_Formatted_String(scsiIoCtx->device, VERBOSITY_QUIET, "%s Didn't understand direction\n",
                                               __func__);
        safe_free_aligned(&localSenseBuffer);
        return BAD_PARAMETER;
    }

    // Set timeout
    const uint32_t deviceTimeout = get_tDevice_Default_Command_Timeout(scsiIoCtx->device);
    if (deviceTimeout > 0 && deviceTimeout > scsiIoCtx->timeout)
    {
        io_hdr.timeout = deviceTimeout;
        // this check is to make sure on commands that set a very VERY large timeout (*cough* *cough* ata security) that
        // we DON'T do a conversion and leave the time as the max...
        if (deviceTimeout < SG_MAX_CMD_TIMEOUT_SECONDS)
        {
            io_hdr.timeout *= 1000; // convert to milliseconds
        }
        else
        {
            io_hdr.timeout = UINT32_MAX; // no timeout or maximum timeout
        }
    }
    else
    {
        if (scsiIoCtx->timeout != 0)
        {
            io_hdr.timeout = scsiIoCtx->timeout;
            // this check is to make sure on commands that set a very VERY large timeout (*cough* *cough* ata security)
            // that we DON'T do a conversion and leave the time as the max...
            if (scsiIoCtx->timeout < SG_MAX_CMD_TIMEOUT_SECONDS)
            {
                io_hdr.timeout *= 1000; // convert to milliseconds
            }
            else
            {
                io_hdr.timeout = UINT32_MAX; // no timeout or maximum timeout
            }
        }
        else
        {
            io_hdr.timeout = DEFAULT_COMMAND_TIMEOUT * 1000; // default to 15 second timeout
        }
    }

    scsiIoCtx->returnStatus.format   = 0xFF;
    scsiIoCtx->returnStatus.senseKey = 0;
    scsiIoCtx->returnStatus.asc      = 0;
    scsiIoCtx->returnStatus.ascq     = 0;

    start_Timer(&commandTimer);
    int ioctlResult = ioctl(scsiIoCtx->device->os_info.fd, SG_IO, &io_hdr);
    stop_Timer(&commandTimer);

    if (ioctlResult < 0)
    {
        set_Device_Last_Error(scsiIoCtx->device, errno);
        ret           = OS_PASSTHROUGH_FAILURE;
        errno_t error = M_STATIC_CAST(errno_t, get_Device_OS_Info_Last_Error(scsiIoCtx->device));
        if (error != 0)
        {
            char* errormsg = get_strerror(error);
            if (errormsg != M_NULLPTR)
            {
                print_tDevice_Verbose_Formatted_String(scsiIoCtx->device, VERBOSITY_COMMAND_VERBOSE, "%d - %s", error,
                                                       errormsg);
                safe_free(&errormsg);
            }
            else
            {
                print_tDevice_Verbose_Formatted_String(scsiIoCtx->device, VERBOSITY_COMMAND_VERBOSE, "%d", error);
            }
        }
    }

    if (localSenseBuffer != M_NULLPTR)
    {
        M_IGNORE_SAFE_ERRNO_CALL(
            safe_memcpy(scsiIoCtx->device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN, localSenseBuffer,
                        SPC3_SENSE_LEN),
            "Using exact same SPC3_SENSE_LEN for both source and destination, so this should never fail");
    }

    // Parse sense data from response
    if (io_hdr.response_len > 0 && io_hdr.response != 0)
    {
        uint8_t* responseBuf           = M_REINTERPRET_CAST(uint8_t*, C_CAST(uintptr_t, io_hdr.response));
        scsiIoCtx->returnStatus.format = responseBuf[0];
        get_Sense_Key_ASC_ASCQ_FRU(responseBuf, io_hdr.response_len, &scsiIoCtx->returnStatus.senseKey,
                                   &scsiIoCtx->returnStatus.asc, &scsiIoCtx->returnStatus.ascq,
                                   &scsiIoCtx->returnStatus.fru);
    }

    // Print SG_IOv4 diagnostic information with device-aware verbosity
    ret = print_tDevice_Verbose_SGIOv4_Info(scsiIoCtx->device, &io_hdr, scsiIoCtx, ret);

    set_tDevice_Last_Command_Completion_Time_NS(scsiIoCtx->device, get_Nano_Seconds(commandTimer));
#    ifdef _DEBUG
    printf("<--%s (%d)\n", __FUNCTION__, ret);
#    endif
    safe_free_aligned(&localSenseBuffer);
    return ret;
}
#endif

static eReturnValues send_sg_io_v3(ScsiIoCtx* M_NONNULL scsiIoCtx)
{
    sg_io_hdr_t   io_hdr;
    uint8_t*      localSenseBuffer = M_NULLPTR;
    eReturnValues ret              = SUCCESS;
    DECLARE_SEATIMER(commandTimer);
#ifdef _DEBUG
    printf("-->%s \n", __FUNCTION__);
#endif

    // int idx = 0;
    //  Start with zapping the io_hdr
    M_INITIALIZE_STRUCTURE(&io_hdr, sizeof(sg_io_hdr_t));

    print_tDevice_Verbose_String(scsiIoCtx->device, VERBOSITY_BUFFERS, "Sending command with send_sg_io_v3\n");

    // Set up the io_hdr
    io_hdr.interface_id = 'S';
    io_hdr.cmd_len      = scsiIoCtx->cdbLength;
    // Use user's sense or local?
    if ((scsiIoCtx->senseDataSize) && (scsiIoCtx->psense != M_NULLPTR))
    {
        if (scsiIoCtx->senseDataSize > UINT8_MAX)
        {
            io_hdr.mx_sb_len = UINT8_MAX;
        }
        else
        {
            io_hdr.mx_sb_len = C_CAST(uint8_t, scsiIoCtx->senseDataSize);
        }
        io_hdr.sbp = scsiIoCtx->psense;
    }
    else
    {
        localSenseBuffer =
            M_REINTERPRET_CAST(uint8_t*, safe_calloc_aligned(SPC3_SENSE_LEN, sizeof(uint8_t),
                                                             get_Device_IO_Minimum_Alignment(scsiIoCtx->device)));
        if (!localSenseBuffer)
        {
            return MEMORY_FAILURE;
        }
        io_hdr.mx_sb_len = SPC3_SENSE_LEN;
        io_hdr.sbp       = localSenseBuffer;
    }

    switch (scsiIoCtx->direction)
    {
    case XFER_NO_DATA:
        io_hdr.dxfer_direction = SG_DXFER_NONE;
        break;
    case XFER_DATA_IN:
        io_hdr.dxfer_direction = SG_DXFER_FROM_DEV;
        break;
    case XFER_DATA_OUT:
        io_hdr.dxfer_direction = SG_DXFER_TO_DEV;
        break;
    case XFER_DATA_IN_OUT:
    case XFER_DATA_OUT_IN:
#if defined(SG_DXFER_UNKNOWN)
        io_hdr.dxfer_direction =
            SG_DXFER_UNKNOWN; // using unknown because SG_DXFER_TO_FROM_DEV is described as something different to use
                              // with indirect IO as it copied into kernel buffers before transfer.
#else
        io_hdr.dxfer_direction = -5; // this is what this is defined as in sg.h
#endif // SG_DXFER_UNKNOWN
        break;
    default:
        print_tDevice_Verbose_Formatted_String(scsiIoCtx->device, VERBOSITY_QUIET, "%s Didn't understand direction\n",
                                               __func__);
        safe_free_aligned(&localSenseBuffer);
        return BAD_PARAMETER;
    }

    io_hdr.dxfer_len             = scsiIoCtx->dataLength;
    io_hdr.dxferp                = scsiIoCtx->pdata;
    io_hdr.cmdp                  = scsiIoCtx->cdb;
    const uint32_t deviceTimeout = get_tDevice_Default_Command_Timeout(scsiIoCtx->device);
    if (deviceTimeout > 0 && deviceTimeout > scsiIoCtx->timeout)
    {
        io_hdr.timeout = deviceTimeout;
        // this check is to make sure on commands that set a very VERY large timeout (*cough* *cough* ata security) that
        // we DON'T do a conversion and leave the time as the max...
        if (deviceTimeout < SG_MAX_CMD_TIMEOUT_SECONDS)
        {
            io_hdr.timeout *= 1000; // convert to milliseconds
        }
        else
        {
            io_hdr.timeout = UINT32_MAX; // no timeout or maximum timeout
        }
    }
    else
    {
        if (scsiIoCtx->timeout != 0)
        {
            io_hdr.timeout = scsiIoCtx->timeout;
            // this check is to make sure on commands that set a very VERY large timeout (*cough* *cough* ata security)
            // that we DON'T do a conversion and leave the time as the max...
            if (scsiIoCtx->timeout < SG_MAX_CMD_TIMEOUT_SECONDS)
            {
                io_hdr.timeout *= 1000; // convert to milliseconds
            }
            else
            {
                io_hdr.timeout = UINT32_MAX; // no timeout or maximum timeout
            }
        }
        else
        {
            io_hdr.timeout = DEFAULT_COMMAND_TIMEOUT * 1000; // default to 15 second timeout
        }
    }

    // \revisit: should this be FF or something invalid than 0?
    scsiIoCtx->returnStatus.format   = 0xFF;
    scsiIoCtx->returnStatus.senseKey = 0;
    scsiIoCtx->returnStatus.asc      = 0;
    scsiIoCtx->returnStatus.ascq     = 0;
    // print_io_hdr(&io_hdr);
    // printf("scsiIoCtx->device->os_info.fd = %d\n", scsiIoCtx->device->os_info.fd);
    start_Timer(&commandTimer);
    int ioctlResult = ioctl(scsiIoCtx->device->os_info.fd, SG_IO, &io_hdr);
    stop_Timer(&commandTimer);
    if (ioctlResult < 0)
    {
        set_Device_Last_Error(scsiIoCtx->device, errno);
        ret           = OS_PASSTHROUGH_FAILURE;
        errno_t error = M_STATIC_CAST(errno_t, get_Device_OS_Info_Last_Error(scsiIoCtx->device));
        if (error != 0)
        {
            char* errormsg = get_strerror(error);
            if (errormsg != M_NULLPTR)
            {
                print_tDevice_Verbose_Formatted_String(scsiIoCtx->device, VERBOSITY_COMMAND_VERBOSE, "%d - %s", error,
                                                       errormsg);
                safe_free(&errormsg);
            }
            else
            {
                print_tDevice_Verbose_Formatted_String(scsiIoCtx->device, VERBOSITY_COMMAND_VERBOSE, "%d", error);
            }
        }
    }

    if (localSenseBuffer != M_NULLPTR)
    {
        M_IGNORE_SAFE_ERRNO_CALL(
            safe_memcpy(scsiIoCtx->device->drive_info.lastCommandSenseData, SPC3_SENSE_LEN, localSenseBuffer,
                        SPC3_SENSE_LEN),
            "Using exact same SPC3_SENSE_LEN for both source and destination, so this should never fail");
    }

    // print_io_hdr(&io_hdr);

    if (io_hdr.sb_len_wr > 0)
    {
        scsiIoCtx->returnStatus.format = io_hdr.sbp[0];
        get_Sense_Key_ASC_ASCQ_FRU(io_hdr.sbp, io_hdr.mx_sb_len, &scsiIoCtx->returnStatus.senseKey,
                                   &scsiIoCtx->returnStatus.asc, &scsiIoCtx->returnStatus.ascq,
                                   &scsiIoCtx->returnStatus.fru);
    }

    // Print SG_IOv3 diagnostic information with device-aware verbosity
    ret = print_tDevice_Verbose_SGIOv3_Info(scsiIoCtx->device, &io_hdr, scsiIoCtx, ret);

    set_tDevice_Last_Command_Completion_Time_NS(scsiIoCtx->device, get_Nano_Seconds(commandTimer));
#ifdef _DEBUG
    printf("<--%s (%d)\n", __FUNCTION__, ret);
#endif
    safe_free_aligned(&localSenseBuffer);
    return ret;
}

eReturnValues send_sg_io(ScsiIoCtx* scsiIoCtx)
{
#if defined(SEA_BSG_IOCTL_H)
    if (scsiIoCtx->device->os_info.fdType == LINUX_HANDLE_TYPE_BSG)
    {
        // BSG always use v4 version
        return send_sg_io_v4(scsiIoCtx);
    }
    else if (scsiIoCtx->device->os_info.fdType == LINUX_HANDLE_TYPE_SG &&
             scsiIoCtx->device->os_info.sgDriverVersion.driverVersionValid &&
             scsiIoCtx->device->os_info.sgDriverVersion.majorVersion >= 4)
    {
        // SG v4 driver on /dev/sg*: can use v4 (preferred) or v3
        return send_sg_io_v4(scsiIoCtx);
    }
    else
#endif
    {
        // SG driver 3.x on /dev/sg*, or /dev/sd* block handles: use v3
        return send_sg_io_v3(scsiIoCtx);
    }
}

static int nvme_filter(const struct dirent* entry)
{
    int nvmeHandle = strncmp("nvme", entry->d_name, 4);
    if (nvmeHandle != 0)
    {
        return !nvmeHandle;
    }
    if (safe_strlen(entry->d_name) > 5)
    {
        if (strncmp("nvme-fabrics", entry->d_name, 12) == 0)
        {
            return 0;
        }
        const char* partition = strpbrk(entry->d_name, "p");
        if (partition != M_NULLPTR)
        {
            return nvmeHandle;
        }
        else
        {
            return !nvmeHandle;
        }
    }
    else
    {
        return 0;
    }
}

static int host_filter(const struct dirent* entry)
{
    return !strncmp("host", entry->d_name, 4);
}

static void linux_Rescan_SCSI_Hosts(void)
{
    struct dirent** hosts        = M_NULLPTR;
    const char*     sysSCSIHosts = "/sys/class/scsi_host/";
    const char*     scsiHostScan = "scan";
    int             hostscanres  = scandir(sysSCSIHosts, &hosts, host_filter, alphasort);
    if (hostscanres >= 0)
    {
        for (int iter = 0; iter < hostscanres; ++iter)
        {
            char* hostFileName = M_NULLPTR;
            int   handlestrres = asprintf(&hostFileName, "%s%s/%s", sysSCSIHosts, hosts[iter]->d_name, scsiHostScan);
            if (handlestrres > 0 && hostFileName != M_NULLPTR)
            {
                FILE*              scsiHostFile = M_NULLPTR;
                eConstraintHandler handler      = set_Constraint_Handler(ERR_IGNORE);
                errno_t            err          = safe_fopen(&scsiHostFile, hostFileName, "w");
                if (0 == err)
                {
                    // now write the pattern to the file
                    const char* scsiRescanPattern = "- - -";
                    size_t      writeres =
                        fwrite(scsiRescanPattern, sizeof(char), safe_strlen(scsiRescanPattern), scsiHostFile);
                    if (writeres < safe_strlen(scsiRescanPattern) || 0 != fflush(scsiHostFile))
                    {
                        printf("Error rescanning %s\n", hostFileName);
                    }
                    M_STATIC_CAST(void, fclose(scsiHostFile));
                }
                handler = set_Constraint_Handler(handler);
                safe_free(&hostFileName);
            }
            safe_free_dirent(&hosts[iter]);
        }
    }
    safe_free_dirent(M_REINTERPRET_CAST(struct dirent**, &hosts));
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
//!
//  Exit:
//!   \return SUCCESS - pass, !SUCCESS fail or something went wrong
//
//-----------------------------------------------------------------------------
M_PARAM_RW(1)
OPENSEA_TRANSPORT_API eReturnValues get_Device_Count(uint32_t* M_NONNULL numberOfDevices, uint64_t flags)
{
    uint32_t        num_devs                                      = UINT32_C(0);
    uint32_t        num_nvme_devs                                 = UINT32_C(0);
    int             scandirresult                                 = 0;
    struct dirent** namelist                                      = M_NULLPTR;
    struct dirent** nvmenamelist                                  = M_NULLPTR;
    int (*sortFunc)(const struct dirent**, const struct dirent**) = &alphasort;
#if defined(_GNU_SOURCE)
    sortFunc = &versionsort; // use versionsort instead when available with _GNU_SOURCE
#endif

    if (flags & BUS_RESCAN_ALLOWED)
    {
        linux_Rescan_SCSI_Hosts();
    }

    scandirresult = scandir("/dev", &namelist, sg_filter, sortFunc);
    if (scandirresult >= 0)
    {
        num_devs = C_CAST(uint32_t, scandirresult);
    }
    if (num_devs == 0)
    {
        safe_free_dirent(M_REINTERPRET_CAST(struct dirent**, &namelist));
        // check for SD devices
        scandirresult = scandir("/dev", &namelist, sd_filter, sortFunc);
        if (scandirresult >= 0)
        {
            num_devs = C_CAST(uint32_t, scandirresult);
        }
    }
#if defined(ENABLE_CISS)
    // build a list of devices to scan for physical drives behind a RAID
    ptrRaidHandleToScan raidHandleList      = M_NULLPTR;
    ptrRaidHandleToScan beginRaidHandleList = raidHandleList;
    raidTypeHint        raidHint;
    M_INITIALIZE_STRUCTURE(&raidHint, sizeof(raidTypeHint));
    // need to check if existing sg/sd handles are attached to hpsa or smartpqi drives in addition to /dev/cciss devices
    struct dirent** ccisslist = M_NULLPTR;
    uint32_t        num_ccissdevs = UINT32_C(0);
    scandirresult                 = scandir("/dev", &ccisslist, ciss_filter, sortFunc);
    if (scandirresult >= 0)
    {
        num_ccissdevs = C_CAST(uint32_t, scandirresult);
    }
    if (num_ccissdevs > 0)
    {
        raidHint.cissRAID = true; // true as all the following will be CISS devices
        for (uint32_t cissIter = UINT32_C(0); cissIter < num_ccissdevs; ++cissIter)
        {
            raidHandleList = add_RAID_Handle_If_Not_In_List(beginRaidHandleList, raidHandleList,
                                                            ccisslist[cissIter]->d_name, raidHint);
            if (!beginRaidHandleList)
            {
                beginRaidHandleList = raidHandleList;
            }
            // now free this as we are done with it.
            safe_free_dirent(&ccisslist[cissIter]);
        }
    }
    safe_free_dirent(M_REINTERPRET_CAST(struct dirent**, &ccisslist));
    for (uint32_t iter = UINT32_C(0); iter < num_devs; ++iter)
    {
        // before freeing, check if any of these handles may be a RAID handle
        sysFSLowLevelDeviceInfo sysFsInfo;
        M_INITIALIZE_STRUCTURE(&sysFsInfo, sizeof(sysFSLowLevelDeviceInfo));
        get_Linux_SYS_FS_Info(namelist[iter]->d_name, &sysFsInfo);

        M_INITIALIZE_STRUCTURE(&raidHint, sizeof(raidTypeHint)); // clear out before checking driver name
        if (sysFsInfo.scsiDevType == PERIPHERAL_STORAGE_ARRAY_CONTROLLER_DEVICE)
        {
            if (strcmp(sysFsInfo.driver_info.driverName, "hpsa") == 0 ||
                strcmp(sysFsInfo.driver_info.driverName, "smartpqi") == 0)
            {
                raidHint.cissRAID = true;
                // this handle is a /dev/sg handle with the hpsa or smartpqi driver, so we can scan for cciss devices
                raidHandleList = add_RAID_Handle_If_Not_In_List(beginRaidHandleList, raidHandleList,
                                                                namelist[iter]->d_name, raidHint);
                if (!beginRaidHandleList)
                {
                    beginRaidHandleList = raidHandleList;
                }
            }
        }
    }
#endif // ENABLE_CISS

    // free the list of names to not leak memory
    for (uint32_t iter = UINT32_C(0); iter < num_devs; ++iter)
    {
        safe_free_dirent(&namelist[iter]);
    }
    safe_free_dirent(M_REINTERPRET_CAST(struct dirent**, &namelist));
    // add nvme devices to the list
    scandirresult = scandir("/dev", &nvmenamelist, nvme_filter, sortFunc);
    if (scandirresult >= 0)
    {
        num_nvme_devs = C_CAST(uint32_t, scandirresult);
    }
    // free the nvmenamelist to not leak memory
    for (uint32_t iter = UINT32_C(0); iter < num_nvme_devs; ++iter)
    {
        safe_free_dirent(&nvmenamelist[iter]);
    }
    safe_free_dirent(M_REINTERPRET_CAST(struct dirent**, &nvmenamelist));

    *numberOfDevices = num_devs + num_nvme_devs;

#if defined(ENABLE_CISS)
    uint32_t      cissDeviceCount = UINT32_C(0);
    eReturnValues cissRet         = get_CISS_RAID_Device_Count(&cissDeviceCount, flags, &beginRaidHandleList);
    if (cissRet == SUCCESS)
    {
        *numberOfDevices += cissDeviceCount;
    }
#endif // ENABLE_CISS

    // Clean up RAID handle list
    delete_RAID_List(beginRaidHandleList);

    M_USE_UNUSED(flags);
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
//!   \return SUCCESS - pass, !SUCCESS fail or something went wrong
//
//-----------------------------------------------------------------------------
M_PARAM_RW(1)
OPENSEA_TRANSPORT_API eReturnValues get_Device_List(tDevice* M_NONNULL const ptrToDeviceList,
                                                    uint32_t                 sizeInBytes,
                                                    versionBlock             ver,
                                                    uint64_t                 flags)
{
    eReturnValues returnValue           = SUCCESS;
    uint32_t      numberOfDevices       = UINT32_C(0);
    uint32_t      driveNumber           = UINT32_C(0);
    uint32_t      found                 = UINT32_C(0);
    uint32_t      failedGetDeviceCount  = UINT32_C(0);
    uint32_t      permissionDeniedCount = UINT32_C(0);
    uint32_t      busyDevCount          = UINT32_C(0);
    DECLARE_ZERO_INIT_ARRAY(char, name, 80); // Because get device needs char
    int      fd = -1;
    tDevice* d  = M_NULLPTR;
#if defined(DEGUG_SCAN_TIME)
    DECLARE_SEATIMER(getDeviceTimer);
    DECLARE_SEATIMER(getDeviceListTimer);
#endif // DEGUG_SCAN_TIME
    ptrRaidHandleToScan raidHandleList      = M_NULLPTR;
    ptrRaidHandleToScan beginRaidHandleList = raidHandleList;
    raidTypeHint        raidHint;
    M_INITIALIZE_STRUCTURE(&raidHint, sizeof(raidTypeHint));

    int      scandirresult = 0;
    uint32_t num_sg_devs   = UINT32_C(0);
    uint32_t num_sd_devs   = UINT32_C(0);
    uint32_t num_nvme_devs = UINT32_C(0);

    struct dirent** namelist;
    struct dirent** nvmenamelist;

    eVerbosityLevels listVerbosity = VERBOSITY_DEFAULT;
    if (flags & GET_DEVICE_FUNCS_VERBOSE_COMMAND_NAMES)
    {
        listVerbosity = VERBOSITY_COMMAND_NAMES;
    }
    if (flags & GET_DEVICE_FUNCS_VERBOSE_COMMAND_VERBOSE)
    {
        listVerbosity = VERBOSITY_COMMAND_VERBOSE;
    }
    if (flags & GET_DEVICE_FUNCS_VERBOSE_BUFFERS)
    {
        listVerbosity = VERBOSITY_BUFFERS;
    }

    int (*sortFunc)(const struct dirent**, const struct dirent**) = &alphasort;
#if defined(_GNU_SOURCE)
    sortFunc = &versionsort; // use versionsort instead when available with _GNU_SOURCE
#endif                       // _GNU_SOURCE

    scandirresult = scandir("/dev", &namelist, sg_filter, sortFunc);
    if (scandirresult >= 0)
    {
        num_sg_devs = C_CAST(uint32_t, scandirresult);
    }
    if (num_sg_devs == 0)
    {
        safe_free_dirent(M_REINTERPRET_CAST(struct dirent**, &namelist));
        // check for SD devices
        scandirresult = scandir("/dev", &namelist, sd_filter, sortFunc);
        if (scandirresult >= 0)
        {
            num_sd_devs = C_CAST(uint32_t, scandirresult);
        }
    }
    // add nvme devices to the list
    scandirresult = scandir("/dev", &nvmenamelist, nvme_filter, sortFunc);
    if (scandirresult >= 0)
    {
        num_nvme_devs = C_CAST(uint32_t, scandirresult);
    }
    uint32_t totalDevs = num_sg_devs + num_sd_devs + num_nvme_devs;

    char**   devs = M_REINTERPRET_CAST(char**, safe_calloc(totalDevs + 1, sizeof(char*)));
    uint32_t i    = UINT32_C(0);
    uint32_t j    = UINT32_C(0);
    // add sg/sd devices to the list
    for (; i < (num_sg_devs + num_sd_devs); i++)
    {
        size_t handleSize = (safe_strlen("/dev/") + safe_strlen(namelist[i]->d_name) + 1) * sizeof(char);
        devs[i]           = M_REINTERPRET_CAST(char*, safe_malloc(handleSize));
        if (0 > snprintf_err_handle(devs[i], handleSize, "/dev/%s", namelist[i]->d_name))
        {
            perror("Error setting device handle string");
            safe_free(&devs[i]);
        }
        safe_free_dirent(&namelist[i]);
    }
    // add nvme devices to the list
    for (j = 0; i < totalDevs && j < num_nvme_devs; i++, j++)
    {
        size_t handleSize = (safe_strlen("/dev/") + safe_strlen(nvmenamelist[j]->d_name) + 1) * sizeof(char);
        devs[i]           = M_REINTERPRET_CAST(char*, safe_malloc(handleSize));
        if (0 > snprintf_err_handle(devs[i], handleSize, "/dev/%s", nvmenamelist[j]->d_name))
        {
            perror("Error setting NVMe device handle string");
            safe_free(&devs[i]);
        }
        safe_free_dirent(&nvmenamelist[j]);
    }
    devs[i] = M_NULLPTR; // Added this so the for loop down doesn't cause a segmentation fault.
    safe_free_dirent(M_REINTERPRET_CAST(struct dirent**, &namelist));
    safe_free_dirent(M_REINTERPRET_CAST(struct dirent**, &nvmenamelist));

    struct dirent** ccisslist = M_NULLPTR;
    int             num_ccissdevs = scandir("/dev", &ccisslist, ciss_filter, sortFunc);
    if (num_ccissdevs > 0)
    {
        raidHint.cissRAID = true; // true as all the following will be CISS devices
        for (int cissIter = 0; cissIter < num_ccissdevs; ++cissIter)
        {
            raidHandleList = add_RAID_Handle_If_Not_In_List(beginRaidHandleList, raidHandleList,
                                                            ccisslist[cissIter]->d_name, raidHint);
            if (!beginRaidHandleList)
            {
                beginRaidHandleList = raidHandleList;
            }
            // now free this as we are done with it.
            safe_free_dirent(&ccisslist[cissIter]);
        }
        safe_free_dirent(M_REINTERPRET_CAST(struct dirent**, &ccisslist));
    }

    if (ptrToDeviceList == M_NULLPTR || sizeInBytes == UINT32_C(0))
    {
        returnValue = BAD_PARAMETER;
    }
    else if ((!(validate_Device_Struct(ver))))
    {
        returnValue = LIBRARY_MISMATCH;
    }
    else
    {
        numberOfDevices = sizeInBytes / sizeof(tDevice);
        d               = ptrToDeviceList;
#if defined(DEGUG_SCAN_TIME)
        start_Timer(&getDeviceListTimer);
#endif // DEGUG_SCAN_TIME
        for (driveNumber = 0;
             (driveNumber < MAX_DEVICES_TO_SCAN && driveNumber < totalDevs) && (found < numberOfDevices); ++driveNumber)
        {
            if (!devs[driveNumber] || safe_strlen(devs[driveNumber]) == 0)
            {
                continue;
            }
            M_INITIALIZE_STRUCTURE(name, sizeof(name)); // clear name before reusing it
            if (0 != safe_strcpy(name, sizeof(name), devs[driveNumber]))
            {
                perror("Error copying device handle in get_Device_List (Likely truncation)");
                continue;
            }
            fd = -1;
            // lets try to open the device.
            fd = open(name, O_RDWR | O_NONBLOCK);
            if (fd >= 0)
            {
                close(fd);
                eVerbosityLevels temp = d->deviceVerbosity;
                M_INITIALIZE_STRUCTURE(d, sizeof(tDevice));
                d->deviceVerbosity = temp;
                d->sanity.size     = ver.size;
                d->sanity.version  = ver.version;
#if defined(DEGUG_SCAN_TIME)
                DECLARE_SEATIMER(getDeviceTimer);
                start_Timer(&getDeviceTimer);
#endif // DEGUG_SCAN_TIME
                d->dFlags         = flags;
                eReturnValues ret = get_Device(name, d);
#if defined(DEGUG_SCAN_TIME)
                stop_Timer(&getDeviceTimer);
                printf("Time to get %s = %fms\n", name, get_Milli_Seconds(getDeviceTimer));
#endif // DEGUG_SCAN_TIME
                if (ret != SUCCESS)
                {
                    failedGetDeviceCount++;
                }
                else
                {
                    M_INITIALIZE_STRUCTURE(&raidHint, sizeof(raidTypeHint));
#if defined(ENABLE_CISS)
                    // check that we are only scanning a SCSI controller for RAID to avoid duplicates
                    // NOTE: If num_sg_devs == 0, then the sg driver is missing and SCSI controllers do not get /dev/sd
                    // handles, so we will skip this check in this special case.
                    //       This special case exists because sometimes a kernel is built and deployed without the SG
                    //       driver enabled, but we still want to detect RAID devices, so we don't want to skip
                    //       enumerating a RAID when all we see are the logical RAID volumes -TJE
                    if (get_bit_range_uint8(d->drive_info.scsiVpdData.inquiryData[0], 4, 0) ==
                            PERIPHERAL_STORAGE_ARRAY_CONTROLLER_DEVICE ||
                        num_sg_devs == 0)
                    {
                        if (strcmp(d->drive_info.driver_info.driverName, "hpsa") == 0 ||
                            strcmp(d->drive_info.driver_info.driverName, "smartpqi") == 0)
                        {
                            raidHint.cissRAID = true;
                            // this handle is a /dev/sg handle with the hpsa or smartpqi driver, so we can scan for
                            // cciss devices
                            raidHandleList =
                                add_RAID_Handle_If_Not_In_List(beginRaidHandleList, raidHandleList, name, raidHint);
                            if (!beginRaidHandleList)
                            {
                                beginRaidHandleList = raidHandleList;
                            }
                        }
                    }
#endif // ENABLE_CISS
                }
                found++;
                d++;
            }
            else
            {
                if (VERBOSITY_COMMAND_NAMES <= listVerbosity)
                {
                    print_str("Failed open, reason: ");
                    print_Errno_To_Screen(errno);
                }
                ++failedGetDeviceCount;
                switch (errno)
                {
                case EACCES:
                    ++permissionDeniedCount;
                    break;
                case EBUSY:
                    ++busyDevCount;
                    break;
                default:
                    break;
                }
            }
            // free the dev[deviceNumber] since we are done with it now.
            safe_free(&devs[driveNumber]);
        }

#if defined(ENABLE_CISS)
        uint32_t cissDeviceCount = numberOfDevices - found;
        if (cissDeviceCount > 0)
        {
            eReturnValues cissRet = get_CISS_RAID_Device_List(
                &ptrToDeviceList[found], cissDeviceCount * sizeof(tDevice), ver, flags, &beginRaidHandleList);
            if (returnValue == SUCCESS && cissRet != SUCCESS)
            {
                // this will override the normal ret if it is already set to success with the CISS return value
                returnValue = cissRet;
            }
        }
#endif // ENABLE_CISS

        // Clean up RAID handle list
        delete_RAID_List(beginRaidHandleList);

#if defined(DEGUG_SCAN_TIME)
        stop_Timer(&getDeviceListTimer);
        printf("Time to get all device = %fms\n", get_Milli_Seconds(getDeviceListTimer));
#endif // DEGUG_SCAN_TIME
       // check specific cases first before going into a failure mode.
        if (permissionDeniedCount == totalDevs)
        {
            returnValue = PERMISSION_DENIED;
        }
        else if (busyDevCount == totalDevs)
        {
            returnValue = DEVICE_BUSY;
        }
        else if (failedGetDeviceCount == totalDevs)
        {
            returnValue = FAILURE;
        }
        else if (failedGetDeviceCount > 0)
        {
            returnValue = WARN_NOT_ALL_DEVICES_ENUMERATED;
        }
    }

    safe_free(M_REINTERPRET_CAST(void**, &devs));
    if (VERBOSITY_COMMAND_NAMES <= listVerbosity)
    {
        printf("Get device list returning %d\n", returnValue);
    }
    return returnValue;
}

//-----------------------------------------------------------------------------
//
//  close_Device()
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
M_PARAM_RW(1) OPENSEA_TRANSPORT_API eReturnValues close_Device(tDevice* dev)
{
    int retValue = 0;

    if (dev != M_NULLPTR)
    {
        if (dev->os_info.cissDeviceData)
        {
            close_CISS_RAID_Device(dev);
        }
        else
        {
            retValue                = close(dev->os_info.fd);
            dev->os_info.last_error = errno;

            if (dev->os_info.secondHandleValid && is_Block_Device_Handle(dev->os_info.secondName) &&
                is_SCSI_Generic_Handle(get_Device_Handle_Name(dev)) && dev->os_info.fd2Opened)
            {
                if (close(dev->os_info.fd2) == 0)
                {
                    dev->os_info.fd2     = -1;
                    dev->os_info.fd2Type = LINUX_HANDLE_TYPE_UNKNOWN;
                }
            }

            if (dev->os_info.thirdHandleValid && is_Block_SCSI_Generic_Handle(dev->os_info.thirdName) &&
                is_SCSI_Generic_Handle(get_Device_Handle_Name(dev)) && dev->os_info.fd3Opened)
            {
                if (close(dev->os_info.fd3) == 0)
                {
                    dev->os_info.fd3     = -1;
                    dev->os_info.fd3Type = LINUX_HANDLE_TYPE_UNKNOWN;
                }
            }
        }

        if (retValue == 0)
        {
            dev->os_info.fd = -1;
            return SUCCESS;
        }
        else
        {
            return FAILURE;
        }
    }
    else
    {
        return MEMORY_FAILURE;
    }
}

//! \brief Kernel (core.c, nvme_execute_rq): 0 = success; >0 = the CQE status field as
//! returned by the drive, phase bit already stripped (nvme_try_complete_req: >> 1):
//! SC@7:0, SCT@10:8, CRD@12:11, M@13, DNR@14. << 17 places it in the raw CQE DW3
//! positions (SF 31:17) that get_NVMe_Status() decodes (SC@24:17, SCT@27:25).
//! CID is not returned so the low word stays zero. A positive value means the drive
//! FAILED the command; set_NVMe_Last_Completion() maps it to eReturnValues.
#define LINUX_NVME_STATUS_SHIFT_TO_SPEC_POSITION (17)

M_PARAM_RW(1) eReturnValues send_NVMe_IO(nvmeCmdCtx* M_NONNULL nvmeIoCtx)
{
#if !defined(DISABLE_NVME_PASSTHROUGH)
    eReturnValues ret = SUCCESS; // NVME_SC_SUCCESS;//This defined value used to exist in some version of nvme.h but is
                                 // missing in nvme_ioctl.h...it was a value of zero, so this should be ok.
    DECLARE_SEATIMER(commandTimer);
    struct nvme_admin_cmd adminCmd;
    struct nvme_user_io nvmCmd; // it's possible that this is not defined in some funky early nvme kernel, but we don't
                                // see that today. This seems to be defined everywhere. -TJE
#    if defined(NVME_IOCTL_IO_CMD)
    struct nvme_passthru_cmd* passThroughCmd =
        (struct nvme_passthru_cmd*)&adminCmd; // setting a pointer since these are defined to be the same. No point in
                                              // allocating yet another structure. - TJE
#    endif                                    // NVME_IOCTL_IO_CMD

    int ioctlResult = 0;

    if (nvmeIoCtx == M_NULLPTR)
    {
        return BAD_PARAMETER;
    }

    switch (nvmeIoCtx->commandType)
    {
    case NVM_ADMIN_CMD:
        M_INITIALIZE_STRUCTURE(&adminCmd, sizeof(struct nvme_admin_cmd));
        adminCmd.opcode       = nvmeIoCtx->cmd.adminCmd.opcode;
        adminCmd.flags        = nvmeIoCtx->cmd.adminCmd.flags;
        adminCmd.rsvd1        = nvmeIoCtx->cmd.adminCmd.rsvd1;
        adminCmd.nsid         = nvmeIoCtx->cmd.adminCmd.nsid;
        adminCmd.cdw2         = nvmeIoCtx->cmd.adminCmd.cdw2;
        adminCmd.cdw3         = nvmeIoCtx->cmd.adminCmd.cdw3;
        adminCmd.metadata     = C_CAST(uint64_t, C_CAST(uintptr_t, nvmeIoCtx->cmd.adminCmd.metadata));
        adminCmd.addr         = C_CAST(uint64_t, C_CAST(uintptr_t, nvmeIoCtx->cmd.adminCmd.addr));
        adminCmd.metadata_len = nvmeIoCtx->cmd.adminCmd.metadataLen;
        adminCmd.data_len     = nvmeIoCtx->dataSize;
        adminCmd.cdw10        = nvmeIoCtx->cmd.adminCmd.cdw10;
        adminCmd.cdw11        = nvmeIoCtx->cmd.adminCmd.cdw11;
        adminCmd.cdw12        = nvmeIoCtx->cmd.adminCmd.cdw12;
        adminCmd.cdw13        = nvmeIoCtx->cmd.adminCmd.cdw13;
        adminCmd.cdw14        = nvmeIoCtx->cmd.adminCmd.cdw14;
        adminCmd.cdw15        = nvmeIoCtx->cmd.adminCmd.cdw15;
        adminCmd.timeout_ms   = (nvmeIoCtx->timeout ? nvmeIoCtx->timeout : DEFAULT_COMMAND_TIMEOUT) * 1000;
        start_Timer(&commandTimer);
        DISABLE_WARNING_SIGN_CONVERSION
        ioctlResult = ioctl(nvmeIoCtx->device->os_info.fd, NVME_IOCTL_ADMIN_CMD, &adminCmd);
        RESTORE_WARNING_SIGN_CONVERSION
        stop_Timer(&commandTimer);
        if (ioctlResult < 0)
        {
            set_Device_Last_Error(nvmeIoCtx->device, errno);
            ret           = OS_PASSTHROUGH_FAILURE;
            errno_t error = M_STATIC_CAST(errno_t, get_Device_OS_Info_Last_Error(nvmeIoCtx->device));
            if (error != 0)
            {
                char* errormsg = get_strerror(error);
                if (errormsg != M_NULLPTR)
                {
                    print_tDevice_Verbose_Formatted_String(nvmeIoCtx->device, VERBOSITY_COMMAND_VERBOSE, "%d - %s",
                                                           error, errormsg);
                    safe_free(&errormsg);
                }
                else
                {
                    print_tDevice_Verbose_Formatted_String(nvmeIoCtx->device, VERBOSITY_COMMAND_VERBOSE, "%d", error);
                }
            }
            // NOTE: a negative return is an OS-level error (kernel error in lieu of controller
            // response), so NO CQE was returned; dw3Valid/dw0Valid stay false and
            // set_NVMe_Last_Completion() clears whatever the previous command left behind. We
            // must not fabricate an NVMe status from the errno value.
        }
        else
        {
            // Kernel (drivers/nvme/host/core.c, nvme_execute_rq): 0 = success; >0 = the CQE
            // status field as returned by the drive, with the phase bit already stripped
            // (nvme.h, nvme_try_complete_req: rq->status = le16_to_cpu(status) >> 1). So a
            // positive return has SC@7:0, SCT@10:8, CRD@12:11, M@13, DNR@14; shifting << 17
            // places it in the raw CQE DW3 positions (SF 31:17) that get_NVMe_Status() decodes
            // (SC@24:17, SCT@27:25). CID is not returned by the ioctl, so the low word stays
            // zero. A positive value therefore means the drive FAILED the command; the
            // completion decode in set_NVMe_Last_Completion() maps it to the proper eReturnValues.
            nvmeIoCtx->commandCompletionData.dw3Valid = true;
            if (ioctlResult > 0)
            {
                nvmeIoCtx->commandCompletionData.statusAndCID =
                    C_CAST(uint32_t, C_CAST(uint16_t, ioctlResult)) << LINUX_NVME_STATUS_SHIFT_TO_SPEC_POSITION;
            }
            // On a >= 0 return the kernel writes back CDW0 before returning (ioctl.c
            // put_user(result, &ucmd->result)), so capture the command-specific result.
            nvmeIoCtx->commandCompletionData.dw0Valid        = true;
            nvmeIoCtx->commandCompletionData.commandSpecific = adminCmd.result;
        }
        break;
    case NVM_CMD:
        // check opcode to perform the correct IOCTL
        switch (nvmeIoCtx->cmd.nvmCmd.opcode)
        {
        case NVME_CMD_READ:
        case NVME_CMD_WRITE:
            // use user IO cmd structure and SUBMIT_IO IOCTL
            M_INITIALIZE_STRUCTURE(&nvmCmd, sizeof(nvmCmd));
            nvmCmd.opcode   = nvmeIoCtx->cmd.nvmCmd.opcode;
            nvmCmd.flags    = nvmeIoCtx->cmd.nvmCmd.flags;
            nvmCmd.control  = M_Word1(nvmeIoCtx->cmd.nvmCmd.cdw12);
            nvmCmd.nblocks  = M_Word0(nvmeIoCtx->cmd.nvmCmd.cdw12);
            nvmCmd.rsvd     = RESERVED;
            nvmCmd.metadata = C_CAST(uint64_t, C_CAST(uintptr_t, nvmeIoCtx->cmd.nvmCmd.metadata));
            nvmCmd.addr     = C_CAST(uint64_t, C_CAST(uintptr_t, nvmeIoCtx->ptrData));
            nvmCmd.slba     = dwords_To_Uint64(nvmeIoCtx->cmd.nvmCmd.cdw11, nvmeIoCtx->cmd.nvmCmd.cdw10);
            nvmCmd.dsmgmt   = nvmeIoCtx->cmd.nvmCmd.cdw13;
            nvmCmd.reftag   = nvmeIoCtx->cmd.nvmCmd.cdw14;
            nvmCmd.apptag   = M_Word0(nvmeIoCtx->cmd.nvmCmd.cdw15);
            nvmCmd.appmask  = M_Word1(nvmeIoCtx->cmd.nvmCmd.cdw15);
            start_Timer(&commandTimer);
            DISABLE_WARNING_SIGN_CONVERSION
            ioctlResult = ioctl(nvmeIoCtx->device->os_info.fd, NVME_IOCTL_SUBMIT_IO, &nvmCmd);
            RESTORE_WARNING_SIGN_CONVERSION
            stop_Timer(&commandTimer);
            if (ioctlResult < 0)
            {
                set_Device_Last_Error(nvmeIoCtx->device, errno);
                ret           = OS_PASSTHROUGH_FAILURE;
                errno_t error = M_STATIC_CAST(errno_t, get_Device_OS_Info_Last_Error(nvmeIoCtx->device));
                if (error != 0)
                {
                    char* errormsg = get_strerror(error);
                    if (errormsg != M_NULLPTR)
                    {
                        print_tDevice_Verbose_Formatted_String(nvmeIoCtx->device, VERBOSITY_COMMAND_VERBOSE, "%d - %s",
                                                               error, errormsg);
                        safe_free(&errormsg);
                    }
                    else
                    {
                        print_tDevice_Verbose_Formatted_String(nvmeIoCtx->device, VERBOSITY_COMMAND_VERBOSE, "%d",
                                                               error);
                    }
                }
                // NOTE: a negative return is an OS-level error, so NO CQE was returned; dw3Valid
                // stays false and set_NVMe_Last_Completion() clears the previous command's result.
                // We must not fabricate an NVMe status from the errno value.
            }
            else
            {
                // Kernel (core.c, nvme_execute_rq): 0 = success; >0 = the CQE status field as
                // returned by the drive, phase bit already stripped (nvme_try_complete_req: >> 1):
                // SC@7:0, SCT@10:8, CRD@12:11, M@13, DNR@14. << 17 places it in the raw CQE DW3
                // positions (SF 31:17) that get_NVMe_Status() decodes (SC@24:17, SCT@27:25).
                // CID is not returned so the low word stays zero. A positive value means the drive
                // FAILED the command; set_NVMe_Last_Completion() maps it to eReturnValues.
                nvmeIoCtx->commandCompletionData.dw3Valid = true;
                if (ioctlResult > 0)
                {
                    nvmeIoCtx->commandCompletionData.statusAndCID =
                        C_CAST(uint32_t, C_CAST(uint16_t, ioctlResult)) << LINUX_NVME_STATUS_SHIFT_TO_SPEC_POSITION;
                }
                // TODO: How do we set the command specific result on read/write? The
                // NVME_IOCTL_SUBMIT_IO struct (nvme_user_io) has no result field, so the kernel
                // does not return CDW0 on this path.
            }
            break;
        default:
#    if defined(NVME_IOCTL_IO_CMD)
            // use the generic passthrough command structure and IO_CMD
            M_INITIALIZE_STRUCTURE(passThroughCmd, sizeof(struct nvme_passthru_cmd));
            passThroughCmd->opcode   = nvmeIoCtx->cmd.nvmCmd.opcode;
            passThroughCmd->flags    = nvmeIoCtx->cmd.nvmCmd.flags;
            passThroughCmd->rsvd1    = RESERVED;
            passThroughCmd->nsid     = nvmeIoCtx->cmd.nvmCmd.nsid;
            passThroughCmd->cdw2     = nvmeIoCtx->cmd.nvmCmd.cdw2;
            passThroughCmd->cdw3     = nvmeIoCtx->cmd.nvmCmd.cdw3;
            passThroughCmd->metadata = C_CAST(uint64_t, C_CAST(uintptr_t, nvmeIoCtx->cmd.nvmCmd.metadata));
            passThroughCmd->addr     = C_CAST(uint64_t, C_CAST(uintptr_t, nvmeIoCtx->ptrData));
            passThroughCmd->metadata_len =
                M_DoubleWord0(nvmeIoCtx->cmd.nvmCmd.prp2);    // guessing here since I don't really know - TJE
            passThroughCmd->data_len   = nvmeIoCtx->dataSize; // Or do I use the other PRP2 data? Not sure - TJE
                                                              // //M_DWord1(nvmeIoCtx->cmd.nvmCmd.prp2);//guessing here
                                                              // since I don't really know - TJE
            passThroughCmd->cdw10      = nvmeIoCtx->cmd.nvmCmd.cdw10;
            passThroughCmd->cdw11      = nvmeIoCtx->cmd.nvmCmd.cdw11;
            passThroughCmd->cdw12      = nvmeIoCtx->cmd.nvmCmd.cdw12;
            passThroughCmd->cdw13      = nvmeIoCtx->cmd.nvmCmd.cdw13;
            passThroughCmd->cdw14      = nvmeIoCtx->cmd.nvmCmd.cdw14;
            passThroughCmd->cdw15      = nvmeIoCtx->cmd.nvmCmd.cdw15;
            passThroughCmd->timeout_ms = (nvmeIoCtx->timeout ? nvmeIoCtx->timeout : DEFAULT_COMMAND_TIMEOUT) *
                                         1000; // timeout is in seconds, so converting to milliseconds
            start_Timer(&commandTimer);
            DISABLE_WARNING_SIGN_CONVERSION
            ioctlResult = ioctl(nvmeIoCtx->device->os_info.fd, NVME_IOCTL_IO_CMD, passThroughCmd);
            RESTORE_WARNING_SIGN_CONVERSION
            stop_Timer(&commandTimer);
            if (ioctlResult < 0)
            {
                set_Device_Last_Error(nvmeIoCtx->device, errno);
                ret           = OS_PASSTHROUGH_FAILURE;
                errno_t error = M_STATIC_CAST(errno_t, get_Device_OS_Info_Last_Error(nvmeIoCtx->device));
                if (error != 0)
                {
                    char* errormsg = get_strerror(error);
                    if (errormsg != M_NULLPTR)
                    {
                        print_tDevice_Verbose_Formatted_String(nvmeIoCtx->device, VERBOSITY_COMMAND_VERBOSE, "%d - %s",
                                                               error, errormsg);
                        safe_free(&errormsg);
                    }
                    else
                    {
                        print_tDevice_Verbose_Formatted_String(nvmeIoCtx->device, VERBOSITY_COMMAND_VERBOSE, "%d",
                                                               error);
                    }
                }
                // NOTE: a negative return is an OS-level error, so NO CQE was returned; dw3Valid
                // stays false and set_NVMe_Last_Completion() clears the previous command's result.
                // We must not fabricate an NVMe status from the errno value.
            }
            else
            {
                // Kernel (core.c, nvme_execute_rq): 0 = success; >0 = the CQE status field as
                // returned by the drive, phase bit already stripped (nvme_try_complete_req: >> 1):
                // SC@7:0, SCT@10:8, CRD@12:11, M@13, DNR@14. << 17 places it in the raw CQE DW3
                // positions (SF 31:17) that get_NVMe_Status() decodes (SC@24:17, SCT@27:25).
                // CID is not returned so the low word stays zero. A positive value means the drive
                // FAILED the command; set_NVMe_Last_Completion() maps it to eReturnValues.
                nvmeIoCtx->commandCompletionData.dw3Valid = true;
                if (ioctlResult > 0)
                {
                    nvmeIoCtx->commandCompletionData.statusAndCID =
                        C_CAST(uint32_t, C_CAST(uint16_t, ioctlResult)) << LINUX_NVME_STATUS_SHIFT_TO_SPEC_POSITION;
                }
                // On a >= 0 return the kernel writes back CDW0 before returning (ioctl.c
                // put_user(cmd.result, &ucmd->result)), so capture the command-specific result.
                nvmeIoCtx->commandCompletionData.dw0Valid        = true;
                nvmeIoCtx->commandCompletionData.commandSpecific = passThroughCmd->result;
            }
#    else
            ret = OS_COMMAND_NOT_AVAILABLE;
#    endif // NVME_IOCTL_IO_CMD
            break;
        }
        break;
    default:
        return BAD_PARAMETER;
        break;
    }
    set_tDevice_Last_Command_Completion_Time_NS(nvmeIoCtx->device, get_Nano_Seconds(commandTimer));

    if (nvmeIoCtx->device->delay_io)
    {
        delay_Milliseconds(nvmeIoCtx->device->delay_io);
        print_tDevice_Verbose_Formatted_String(nvmeIoCtx->device, VERBOSITY_COMMAND_NAMES,
                                               "Delaying between commands %d seconds to reduce IO impact",
                                               nvmeIoCtx->device->delay_io);
    }

    return ret;
#else  // DISABLE_NVME_PASSTHROUGH
    return OS_COMMAND_NOT_AVAILABLE;
#endif // DISABLE_NVME_PASSTHROUGH
}

M_PARAM_RW(1)
static eReturnValues linux_NVMe_Reset(tDevice* M_NONNULL device, bool subsystemReset)
{
#if !defined(DISABLE_NVME_PASSTHROUGH) && defined(NVME_IOCTL_SUBSYS_RESET) && defined(NVME_IOCTL_RESET)
    // Can only do a reset on a controller handle. Need to get the controller handle if this is a namespace handle!!!
    eReturnValues ret           = OS_PASSTHROUGH_FAILURE;
    int           handleToReset = device->os_info.fd;
    DECLARE_SEATIMER(commandTimer);
    int  ioRes                  = 0;
    bool openedControllerHandle = false; // used so we can close the handle at the end.
    // Need to make sure the handle we use to issue the reset is a controller handle and not a namespace handle.
    char*       endptr = M_NULLPTR;
    const char* handle = strstr(get_Device_Handle_Name(device), "/dev/nvme");
    if (handle)
    {
        handle += safe_strlen("/dev/nvme");
    }
    else
    {
        return FAILURE;
    }
    unsigned long controller  = 0UL;
    unsigned long namespaceID = 0UL;
    if (0 != safe_strtoul(&controller, handle, &endptr, BASE_10_DECIMAL))
    {
        return FAILURE;
    }
    if (endptr && safe_strlen(endptr) > SIZE_T_C(1) && endptr[0] == 'n')
    {
        handle += 1;
        if (0 != safe_strtoul(&namespaceID, handle, &endptr, BASE_10_DECIMAL))
        {
            return FAILURE;
        }
    }
    else
    {
        return FAILURE;
    }
    // found a namespace. Need to open a controller handle instead and use it.
    DECLARE_ZERO_INIT_ARRAY(char, controllerHandle, 40);
    if (0 > snprintf_err_handle(controllerHandle, 40, "/dev/nvme%lu", controller))
    {
        perror("Error setting controller handle string");
        return MEMORY_FAILURE;
    }
    if ((handleToReset = open(controllerHandle, O_RDWR | O_NONBLOCK)) < 0)
    {
        set_Device_Last_Error(device, errno);
        errno_t error = M_STATIC_CAST(errno_t, get_Device_OS_Info_Last_Error(device));
        if (error != 0)
        {
            char* errormsg = get_strerror(error);
            if (errormsg != M_NULLPTR)
            {
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                                       "Error opening controller handle for nvme reset: %d - %s", error,
                                                       errormsg);
                safe_free(&errormsg);
            }
            else
            {
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                                       "Error opening controller handle for nvme reset: %d", error);
            }
        }
        if (errno == EACCES)
        {
            return PERMISSION_DENIED;
        }
        else
        {
            return OS_PASSTHROUGH_FAILURE;
        }
    }
    openedControllerHandle = true;
    set_Device_Last_Error(device, 0);
    if (subsystemReset)
    {
        start_Timer(&commandTimer);
        ioRes = ioctl(handleToReset, NVME_IOCTL_SUBSYS_RESET);
        stop_Timer(&commandTimer);
    }
    else
    {
        start_Timer(&commandTimer);
        ioRes = ioctl(handleToReset, NVME_IOCTL_RESET);
        stop_Timer(&commandTimer);
    }
    print_Command_Time_Verbose(device, VERBOSITY_COMMAND_VERBOSE, get_tDevice_Last_Command_Completion_Time_NS(device));
    if (ioRes < 0)
    {
        // failed!
        set_Device_Last_Error(device, errno);
        errno_t error = M_STATIC_CAST(errno_t, get_Device_OS_Info_Last_Error(device));
        if (error != 0)
        {
            char* errormsg = get_strerror(error);
            if (errormsg != M_NULLPTR)
            {
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Error: %d - %s", error,
                                                       errormsg);
                safe_free(&errormsg);
            }
            else
            {
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_VERBOSE, "Error: %d", error);
            }
        }
    }
    else
    {
        // success!
        ret = SUCCESS;
    }
    if (openedControllerHandle)
    {
        // close the controller handle we opened in this function
        close(handleToReset);
    }
    return ret;
#else  // DISABLE_NVME_PASSTHROUGH
    return OS_COMMAND_NOT_AVAILABLE;
#endif // DISABLE_NVME_PASSTHROUGH
}

M_PARAM_RO(1) eReturnValues os_nvme_Reset(const tDevice* M_NONNULL device)
{
#if !defined(DISABLE_NVME_PASSTHROUGH)
    eReturnValues ret = SUCCESS;
    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending NVMe Reset\n");
    ret = linux_NVMe_Reset(M_CONST_CAST(tDevice*, device), false);
    print_tDevice_Return_Enum(device, "NVMe Reset", ret);
    return ret;
#else  // DISABLE_NVME_PASSTHROUGH
    return OS_COMMAND_NOT_AVAILABLE;
#endif // DISABLE_NVME_PASSTHROUGH
}

M_PARAM_RO(1) eReturnValues os_nvme_Subsystem_Reset(const tDevice* M_NONNULL device)
{
#if !defined(DISABLE_NVME_PASSTHROUGH)
    eReturnValues ret = SUCCESS;
    print_tDevice_Verbose_String(device, VERBOSITY_COMMAND_NAMES, "Sending NVMe Subsystem Reset\n");
    ret = linux_NVMe_Reset(M_CONST_CAST(tDevice*, device), false);
    print_tDevice_Return_Enum(device, "NVMe Subsystem Reset", ret);
    return ret;
#else  // DISABLE_NVME_PASSTHROUGH
    return OS_COMMAND_NOT_AVAILABLE;
#endif // DISABLE_NVME_PASSTHROUGH
}

// to be used with a deep scan???
// fd must be a controller handle
#if defined(_DEBUG)
// making this a debug flagged call since it is currently an unused function. We should look into how to appropriately
// support this.-TJE
M_FILE_DESCRIPTOR(1)
static eReturnValues nvme_Namespace_Rescan(int fd)
{
#    if defined(NVME_IOCTL_RESCAN) // This IOCTL is not available on older kernels, which is why this is checked like
                                   // this - TJE
    eReturnValues ret   = OS_PASSTHROUGH_FAILURE;
    int           ioRes = ioctl(fd, NVME_IOCTL_RESCAN);
    if (ioRes < 0)
    {
        // failed!
        perror("NVMe Rescan");
    }
    else
    {
        // success!
        ret = SUCCESS;
    }
    return ret;
#    else
    M_USE_UNUSED(fd);
    return OS_COMMAND_NOT_AVAILABLE;
#    endif
}
#endif //_DEBUG

// Case to remove this from sg_helper.h/c and have a platform/lin/pci-herlper.h vs platform/win/pci-helper.c

M_PARAM_WO_SIZE(2, 3)
eReturnValues pci_Read_Bar_Reg(const tDevice* M_NONNULL device, uint8_t* M_NONNULL pData, uint32_t dataSize)
{
#if !defined(DISABLE_NVME_PASSTHROUGH)
    eReturnValues ret     = UNKNOWN;
    int           fd      = 0;
    void*         barRegs = M_NULLPTR;
    DECLARE_ZERO_INIT_ARRAY(char, sysfsPath, PATH_MAX);
    if (0 > snprintf_err_handle(sysfsPath, PATH_MAX, "/sys/block/%s/device/resource0", device->os_info.name))
    {
        perror("Error setting file name and path to read PCIe BAR registers\n");
        return MEMORY_FAILURE;
    }
    fd = open(sysfsPath, O_RDONLY);
    if (fd >= 0)
    {
        //
        barRegs = mmap(0, dataSize, PROT_READ, MAP_SHARED, fd, 0);
        if (barRegs != MAP_FAILED)
        {
            ret = SUCCESS;
            if (0 != safe_memcpy(pData, dataSize, barRegs, dataSize))
            {
                ret = MEMORY_FAILURE;
            }
        }
        else
        {
            ret = FAILURE;
        }
        close(fd);
    }
    else
    {
        print_tDevice_Verbose_Formatted_String(device, VERBOSITY_QUIET, "couldn't open device %s\n",
                                               get_Device_Handle_Name(device));
        ret = BAD_PARAMETER;
    }
    return ret;
#else // DISABLE_NVME_PASSTHROUGH
    return OS_COMMAND_NOT_AVAILABLE;
#endif
}

OPENSEA_TRANSPORT_API eReturnValues os_Read(M_ATTR_UNUSED const tDevice* M_NONNULL device,
                                            M_ATTR_UNUSED uint64_t                 lba,
                                            M_ATTR_UNUSED bool                     forceUnitAccess,
                                            M_ATTR_UNUSED uint8_t* M_NONNULL       ptrData,
                                            M_ATTR_UNUSED uint32_t                 dataSize)
{
    return NOT_SUPPORTED;
}

OPENSEA_TRANSPORT_API eReturnValues os_Write(M_ATTR_UNUSED const tDevice* M_NONNULL device,
                                             M_ATTR_UNUSED uint64_t                 lba,
                                             M_ATTR_UNUSED bool                     forceUnitAccess,
                                             M_ATTR_UNUSED uint8_t* M_NONNULL       ptrData,
                                             M_ATTR_UNUSED uint32_t                 dataSize)
{
    return NOT_SUPPORTED;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues os_Verify(M_ATTR_UNUSED const tDevice* M_NONNULL device,
                                              M_ATTR_UNUSED uint64_t                 lba,
                                              M_ATTR_UNUSED uint32_t                 range)
{
    return NOT_SUPPORTED;
}

M_PARAM_RO(1) OPENSEA_TRANSPORT_API eReturnValues os_Flush(M_ATTR_UNUSED const tDevice* M_NONNULL device)
{
    // BLKFLSBUF
    return NOT_SUPPORTED;
}

#define DRIVE_HANDLE_LOCK_RANGE_START  (0)
#define DRIVE_HANDLE_LOCK_RANGE_LENGTH (0) // 0 means full drive/file
M_FILE_DESCRIPTOR(2)
static bool lock_unlock_handle(const tDevice* M_NONNULL device, int fd, bool lock)
{
    struct flock locks;
    bool         success = true;
    M_INITIALIZE_STRUCTURE(&locks, sizeof(struct flock));
    if (lock)
    {
        locks.l_type = F_WRLCK;
    }
    else
    {
        locks.l_type = F_UNLCK;
    }
    locks.l_whence = SEEK_SET;
    locks.l_start  = DRIVE_HANDLE_LOCK_RANGE_START;
    locks.l_len    = DRIVE_HANDLE_LOCK_RANGE_LENGTH;
    fsync(fd);
#if defined(F_OFD_SETLK)
    OSVersionNumber linver;
    M_INITIALIZE_STRUCTURE(&linver, sizeof(OSVersionNumber));
    eReturnValues getVer        = get_Operating_System_Version_And_Name(&linver, M_NULLPTR);
    bool          retryPOSIXstd = false;
    if (getVer == SUCCESS &&
        ((linver.versionType.linuxVersion.kernelVersion > 3) ||
         (linver.versionType.linuxVersion.kernelVersion == 3 && linver.versionType.linuxVersion.majorVersion >= 15)))
    {
        if (fcntl(fd, F_OFD_SETLK, &locks) < 0)
        {
            set_Device_Last_Error(M_CONST_CAST(tDevice*, device), errno);
            errno_t error = M_STATIC_CAST(errno_t, get_Device_OS_Info_Last_Error(device));
            if (error != 0)
            {
                char* errormsg = get_strerror(error);
                if (errormsg != M_NULLPTR)
                {
                    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                                           "Failed to set Linux F_OFD_SETLK %s flags with fcntl: %d - "
                                                           "%s, will retry with standard POSIX method",
                                                           lock ? "lock" : "unlock", error, errormsg);
                    safe_free(&errormsg);
                }
                else
                {
                    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                                           "Failed to set Linux F_OFD_SETLK %s flags with fcntl: %d, "
                                                           "will retry with standard POSIX method",
                                                           lock ? "lock" : "unlock", error);
                }
            }
            retryPOSIXstd = true;
        }
    }
    else
    {
        // less than kernel 3.15
        retryPOSIXstd = true;
    }
    if (retryPOSIXstd)
    {
#endif // F_OFD_SETLK
        if (fcntl(fd, F_SETLK, &locks) < 0)
        {
            set_Device_Last_Error(M_CONST_CAST(tDevice*, device), errno);
            errno_t error = M_STATIC_CAST(errno_t, get_Device_OS_Info_Last_Error(device));
            if (error != 0)
            {
                char* errormsg = get_strerror(error);
                if (errormsg != M_NULLPTR)
                {
                    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                                           "Failed to set POSIX F_SETLK %s flags with fcntl: %d - %s",
                                                           lock ? "lock" : "unlock", error, errormsg);
                    safe_free(&errormsg);
                }
                else
                {
                    print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                                           "Failed to set POSIX F_SETLK %s flags with fcntl: %d",
                                                           lock ? "lock" : "unlock", error);
                }
            }
            success = false;
        }
#if defined(F_OFD_SETLK)
    }
#endif // F_OFD_SETLK
    return success;
}

OPENSEA_TRANSPORT_API M_PARAM_RW(1) eReturnValues os_Get_Exclusive(tDevice* M_NONNULL device)
{
    eReturnValues ret = SUCCESS;
    if (get_Device_Handle_Open_Flags(device) != HANDLE_FLAGS_EXCLUSIVE)
    {
        int attempts = 0;
#define EXCL_ATTEMPT_MAX 2
        int handleFlags = O_RDWR | O_NONBLOCK | O_EXCL;
        const char* reopeningName = get_Device_Handle_Name(device);
        if (device->os_info.fdType == LINUX_HANDLE_TYPE_BSG && device->os_info.thirdHandleValid)
        {
            reopeningName = device->os_info.thirdName;
        }
        else if (device->os_info.fdType == LINUX_HANDLE_TYPE_SD && device->os_info.secondHandleValid)
        {
            reopeningName = device->os_info.secondName;
        }
        // close and reopen if possible with O_EXCL
        // need to do this with both FD and FD2
        close(device->os_info.fd);
        do
        {
            device->os_info.fd = open(reopeningName, handleFlags);
            if (device->os_info.fd < 0)
            {
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                                       "WARNING: Failed to acquire exclusive access to %s\n",
                                                       get_Device_Handle_Name(device));
                handleFlags &= ~O_EXCL;
                ret = FAILURE;
            }
            else
            {
                if (handleFlags & O_EXCL)
                {
                    set_Device_Handle_Open_Flags(device, HANDLE_FLAGS_EXCLUSIVE);
                    ret = SUCCESS;
                }
                else
                {
                    ret = FAILURE;
                }
                break;
            }
            ++attempts;
        } while (attempts < EXCL_ATTEMPT_MAX);
        if (device->os_info.secondHandleValid && is_Block_Device_Handle(device->os_info.secondName) &&
            is_SCSI_Generic_Handle(get_Device_Handle_Name(device)))
        {
            if (device->os_info.fd2Opened)
            {
                close(device->os_info.fd2);
                device->os_info.fd2Opened = false;
                device->os_info.fd2Type   = LINUX_HANDLE_TYPE_UNKNOWN;
            }
            device->dFlags |= HANDLE_RECOMMEND_EXCLUSIVE_ACCESS;
            open_fd2(device);
        }
        if (device->os_info.thirdHandleValid && is_Block_SCSI_Generic_Handle(device->os_info.thirdName) &&
            is_SCSI_Generic_Handle(get_Device_Handle_Name(device)))
        {
            if (device->os_info.fd3Opened)
            {
                close(device->os_info.fd3);
                device->os_info.fd3Opened = false;
                device->os_info.fd3Type   = LINUX_HANDLE_TYPE_UNKNOWN;
            }
            device->dFlags |= HANDLE_RECOMMEND_EXCLUSIVE_ACCESS;
            open_fd3(device);
        }
    }
    return ret;
}

OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Lock_Device(const tDevice* M_NONNULL device)
{
    eReturnValues ret = SUCCESS;
    if (device->os_info.lockCount == UINT16_C(0))
    {
        if (!lock_unlock_handle(device, device->os_info.fd, true))
        {
            ret = FAILURE;
        }
        if (device->os_info.secondHandleValid && is_Block_Device_Handle(device->os_info.secondName) &&
            is_SCSI_Generic_Handle(get_Device_Handle_Name(device)) && device->os_info.fd2Opened)
        {
            lock_unlock_handle(device, device->os_info.fd2, true);
        }
        if (device->os_info.thirdHandleValid && is_Block_SCSI_Generic_Handle(device->os_info.thirdName) &&
            is_SCSI_Generic_Handle(get_Device_Handle_Name(device)) && device->os_info.fd3Opened)
        {
            lock_unlock_handle(device, device->os_info.fd3, true);
        }
    }
    if (ret == SUCCESS && device->os_info.lockCount < UINT16_MAX)
    {
        // Always increment this so we know how many times we've been requested to lock
        ++M_CONST_CAST(tDevice*, device)->os_info.lockCount;
    }
    return ret;
}

OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Unlock_Device(const tDevice* M_NONNULL device)
{
    eReturnValues ret = SUCCESS;
    if (device->os_info.lockCount == UINT16_C(1))
    {
        // only unlock once the number of requests gets back down to here so it will decrement to zero
        if (!lock_unlock_handle(device, device->os_info.fd, false))
        {
            ret = FAILURE;
        }
        if (device->os_info.secondHandleValid && is_Block_Device_Handle(device->os_info.secondName) &&
            is_SCSI_Generic_Handle(get_Device_Handle_Name(device)) && device->os_info.fd2Opened)
        {
            lock_unlock_handle(device, device->os_info.fd2, false);
        }
        if (device->os_info.thirdHandleValid && is_Block_SCSI_Generic_Handle(device->os_info.thirdName) &&
            is_SCSI_Generic_Handle(get_Device_Handle_Name(device)) && device->os_info.fd3Opened)
        {
            lock_unlock_handle(device, device->os_info.fd3, true);
        }
    }
    if (ret == SUCCESS && device->os_info.lockCount > 0)
    {
        --M_CONST_CAST(tDevice*, device)->os_info.lockCount;
    }
    return ret;
}

OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Update_File_System_Cache(const tDevice* M_NONNULL device)
{
    eReturnValues ret        = SUCCESS;
    int*          fdToRescan = M_CONST_CAST(int*, &device->os_info.fd);
#if defined(_DEBUG)
    print_str("Updating file system cache\n");
#endif
    if (device->os_info.secondHandleValid && is_Block_Device_Handle(device->os_info.secondName) &&
        is_SCSI_Generic_Handle(get_Device_Handle_Name(device)) && SUCCESS == open_fd2(M_CONST_CAST(tDevice*, device)))
    {
#if defined(_DEBUG)
        printf("using fd2: %s\n", device->os_info.secondName);
#endif
        fdToRescan = M_CONST_CAST(int*, &device->os_info.fd2);
    }
    fsync(*fdToRescan);
    syncfs(*fdToRescan);

    // Now, call BLKRRPART
#if defined(_DEBUG)
    print_str("Rescanning partition table\n");
#endif
    if (ioctl(*fdToRescan, BLKRRPART) < 0)
    {
        set_Device_Last_Error(M_CONST_CAST(tDevice*, device), errno);
        errno_t error = M_STATIC_CAST(errno_t, get_Device_OS_Info_Last_Error(M_CONST_CAST(tDevice*, device)));
        if (error != 0)
        {
            char* errormsg = get_strerror(error);
            if (errormsg != M_NULLPTR)
            {
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                                       "Error update partition table: %d - %s", error, errormsg);
                safe_free(&errormsg);
            }
            else
            {
                print_tDevice_Verbose_Formatted_String(device, VERBOSITY_COMMAND_NAMES,
                                                       "Error update partition table: %d", error);
            }
        }
        ret = FAILURE;
    }
    return ret;
}

OPENSEA_TRANSPORT_API M_PARAM_RO(1) eReturnValues os_Erase_Boot_Sectors(M_ATTR_UNUSED const tDevice* M_NONNULL device)
{
    // TODO: if BLKZEROOUT available, use this to write zeroes to begining and end of the drive???
    return NOT_SUPPORTED;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues os_Unmount_File_Systems_On_Device(const tDevice* M_NONNULL device)
{
    return unmount_Partitions_From_Device(device->os_info.secondHandleValid ? device->os_info.secondName
                                                                            : get_Device_Handle_Name(device));
}

// For USB: read/write /sys/bus/usb/devices/.../power/control and power/autosuspend_delay_ms
// idleTimeoutMs = UINT32_MAX → write "on" to power/control (prevent autosuspend)
// Restoring → write "auto" and restore the delay in ms
// For SATA: return NOT_SUPPORTED (link PM doesn't cause device resets, no action needed)
M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues os_Disable_Idle_Power(M_ATTR_UNUSED const tDevice* M_NONNULL device)
{
    return NOT_SUPPORTED;
}

M_PARAM_RO(1)
OPENSEA_TRANSPORT_API eReturnValues os_Restore_Idle_Power(M_ATTR_UNUSED const tDevice* M_NONNULL device)
{
    return NOT_SUPPORTED;
}

// This should be at the end of this file to undefine _GNU_SOURCE if this file manually enabled it
#if !defined(GNU_SOURCE_DEFINED_IN_SG_HELPER)
#    undef _GNU_SOURCE // NOLINT
#    undef GNU_SOURCE_DEFINED_IN_SG_HELPER
#endif
