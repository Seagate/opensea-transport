// SPDX-License-Identifier: MPL-2.0
//
// Do NOT modify or remove this copyright and license
//
// Copyright (c) 2026-2026 Seagate Technology LLC and/or its Affiliates, All Rights Reserved
//
// This software is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// ******************************************************************************************

//! \file win_overlapped_io.h
//! \brief Bounded-timeout waiting helpers for overlapped (asynchronous) Windows I/O issued
//!        with an OVERLAPPED structure and a completion event, replacing the old
//!        block-forever GetOverlappedResult(..., TRUE) call.
//! \copyright Do NOT modify or remove this copyright and license (see file header).

#pragma once

#if !defined(_WIN32)
#    error "win_overlapped_io.h is Windows only and must only be included when _WIN32 is defined"
#endif

#include "common_public.h"
#include "common_types.h"
#include "sleep.h" // for the high-resolution sleep used in the no-event polling loop
#include "type_conversion.h" // for M_STATIC_CAST (C++-mode friendly casts)

#include <windows.h>

#if defined(__cplusplus)
extern "C"
{
#endif

//! Seconds to allow a command to finish AFTER its programmed timeout before giving up and
//! reporting TIMEOUT. This gives a slightly-late but real completion a chance to be reported
//! with its true status instead of a timeout. -TJE
#define WIN_IO_WAIT_GRACE_SECONDS UINT32_C(3)

//! Upper bound (in seconds) for the wait used below. Deliberately kept in sync with
//! WIN_MAX_CMD_TIMEOUT_SECONDS in win_helper.h (we don't include that header here because it
//! pulls in <scsi.h>, which csmi_helper.c doesn't want in its include path). -TJE
#define WIN_OVERLAPPED_MAX_WAIT_SECONDS UINT32_C(108000)

//! Checks a GetLastError() value from a non-blocking GetOverlappedResult() call. The docs
//! guarantee ERROR_IO_PENDING only, but when the OVERLAPPED struct carries a completion
//! event the kernel actually reports ERROR_IO_INCOMPLETE ("Overlapped I/O event is not in a
//! signaled state.") while the I/O is still outstanding. Treating both as "not complete yet"
//! keeps a pending command from being misread as a completed-with-error failure; any other
//! code means the I/O did complete with that status, so it must be reported. -TJE
static M_INLINE BOOL get_Overlapped_IO_Is_Incomplete(DWORD lastError)
{
    if ((ERROR_IO_PENDING == lastError) || (ERROR_IO_INCOMPLETE == lastError))
    {
        return TRUE;
    }
    return FALSE;
}

//! Returns the timeout (in seconds) to use for waiting when the command didn't program its
//! own timeout: the device's default command timeout, or DEFAULT_COMMAND_TIMEOUT if that is
//! not set. -TJE
static M_INLINE uint32_t get_Default_Overlapped_Wait_Timeout(const tDevice* M_NONNULL device)
{
    uint32_t timeout = get_tDevice_Default_Command_Timeout(device);
    return (timeout > UINT32_C(0)) ? timeout : DEFAULT_COMMAND_TIMEOUT;
}

//! Wait up to a command's programmed timeout (plus WIN_IO_WAIT_GRACE_SECONDS) for a pending
//! overlapped I/O to complete, instead of blocking indefinitely. -TJE
//!
//! Call this after DeviceIoControl()/ReadFile()/WriteFile() returned with last error
//! ERROR_IO_PENDING, using the same OVERLAPPED structure (with completion event) that was
//! passed to the I/O call.
//!
//! IMPORTANT: When this returns TIMEOUT the I/O is still pending, so the caller MUST NOT
//! free or read the input/output buffers passed to the I/O call, and MUST NOT close
//! overlapped->hEvent (the kernel may still signal it). Those resources are intentionally
//! leaked by the caller, which is acceptable because this only happens when the driver is
//! hung well past the timeout it was told to abort at via the command's TimeOutValue/SRB
//! Timeout.
//!
//! On return, GetLastError() holds either the real completion error (SUCCESS/FAILURE) or
//! ERROR_TIMEOUT (TIMEOUT), so callers can keep their existing
//! set_Device_Last_Error(..., GetLastError()) pattern. -TJE
//!
//! \param hIo The handle the I/O was issued on.
//! \param overlapped The OVERLAPPED structure the I/O was issued with (hEvent may be NULL).
//! \param bytesReturned Receives the bytes transferred on completion (may be NULL).
//! \param device Used for verbose logging (may be NULL).
//! \param effectiveTimeoutSeconds The timeout (in seconds) actually programmed into the
//!        command, e.g. the SCSI SRB or NVMe TimeOutValue, or the CSMI IOCTL timeout. A
//!        value of 0 uses DEFAULT_COMMAND_TIMEOUT; values above
//!        WIN_OVERLAPPED_MAX_WAIT_SECONDS are clamped.
static M_INLINE eReturnValues win_Wait_For_Overlapped_IO_Completion(HANDLE M_NONNULL           hIo,
                                                                    OVERLAPPED* M_NONNULL      overlapped,
                                                                    DWORD* M_NULLABLE         bytesReturned,
                                                                    const tDevice* M_NULLABLE device,
                                                                    uint32_t                 effectiveTimeoutSeconds)
{
    if (effectiveTimeoutSeconds == UINT32_C(0))
    {
        effectiveTimeoutSeconds = DEFAULT_COMMAND_TIMEOUT;
    }
    if (effectiveTimeoutSeconds > WIN_OVERLAPPED_MAX_WAIT_SECONDS)
    {
        effectiveTimeoutSeconds = WIN_OVERLAPPED_MAX_WAIT_SECONDS;
    }

    // Fast path: the command may already be complete, in which case this returns its real
    // status immediately without any waiting.
    if (MSFT_BOOL_TRUE(GetOverlappedResult(hIo, overlapped, bytesReturned, FALSE)))
    {
        return SUCCESS;
    }
    if (MSFT_BOOL_FALSE(get_Overlapped_IO_Is_Incomplete(GetLastError())))
    {
        // The I/O completed with an error status; leave it in GetLastError() for the caller.
        return FAILURE;
    }

    // Bounded wait: the command's timeout plus a small grace period.
    uint64_t waitMilliseconds = UINT64_C(1000) * (M_STATIC_CAST(uint64_t, effectiveTimeoutSeconds) + WIN_IO_WAIT_GRACE_SECONDS);
    DWORD    waitResult       = WAIT_TIMEOUT;
    if (overlapped->hEvent != M_NULLPTR)
    {
        waitResult = WaitForSingleObjectEx(overlapped->hEvent, M_STATIC_CAST(DWORD, waitMilliseconds), FALSE);
    }
    else
    {
        // Defensive path: every caller today creates a completion event before issuing the I/O
        // (overlapped->hEvent is never NULL in practice), so this branch is not expected to be
        // taken. It is kept as a guard for any future caller that might issue I/O without an
        // event, so that such a command still gets a bounded wait (by polling) instead of
        // having nothing to wait on. -TJE
        uint64_t polledMilliseconds = UINT64_C(0);
        while (polledMilliseconds < waitMilliseconds)
        {
            delay_Milliseconds(100);
            polledMilliseconds += 100;
            if (MSFT_BOOL_TRUE(GetOverlappedResult(hIo, overlapped, bytesReturned, FALSE)))
            {
                return SUCCESS;
            }
            if (MSFT_BOOL_FALSE(get_Overlapped_IO_Is_Incomplete(GetLastError())))
            {
                return FAILURE;
            }
        }
    }

    if (WAIT_OBJECT_0 == waitResult)
    {
        // Event signalled, so the I/O should be complete; collect the real status.
        if (MSFT_BOOL_TRUE(GetOverlappedResult(hIo, overlapped, bytesReturned, FALSE)))
        {
            return SUCCESS;
        }
        if (MSFT_BOOL_FALSE(get_Overlapped_IO_Is_Incomplete(GetLastError())))
        {
            return FAILURE; // completed with an error
        }
        // Extremely unlikely: event set but the I/O is still pending. Fall through and
        // report TIMEOUT rather than risk touching a buffer the kernel is using.
    }

    // One last chance: the I/O may have completed exactly as the wait expired.
    if (MSFT_BOOL_TRUE(GetOverlappedResult(hIo, overlapped, bytesReturned, FALSE)))
    {
        return SUCCESS;
    }
    if (MSFT_BOOL_FALSE(get_Overlapped_IO_Is_Incomplete(GetLastError())))
    {
        return FAILURE;
    }

    // Still pending after timeout+grace. The driver was told (via the command's
    // TimeOutValue/SRB Timeout) to abort the command, so this path only fires when the
    // driver/stack is genuinely wedged. Report TIMEOUT so the caller can bail out instead
    // of hanging forever. -TJE
    if (device != M_NULLPTR)
    {
        print_tDevice_Verbose_Formatted_String(
            device, VERBOSITY_COMMAND_VERBOSE,
            "Command did not complete within %u second timeout + %u grace seconds, so returning TIMEOUT. The I/O "
            "buffers for this command are intentionally not freed because the kernel may still reference them.\n",
            M_STATIC_CAST(unsigned, effectiveTimeoutSeconds), M_STATIC_CAST(unsigned, WIN_IO_WAIT_GRACE_SECONDS));
    }
    SetLastError(ERROR_TIMEOUT);
    return TIMEOUT;
}

#if defined(__cplusplus)
}
#endif
