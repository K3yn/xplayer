/*
 * usbhsfs_mount.h
 *
 * Copyright (c) 2020-2025, DarkMatterCore <pabloacurielz@gmail.com>.
 * Copyright (c) 2020-2021, XorTroll.
 *
 * This file is part of libusbhsfs (https://github.com/DarkMatterCore/libusbhsfs).
 */

#pragma once

#ifndef __USBHSFS_MOUNT_H__
#define __USBHSFS_MOUNT_H__

#include "usbhsfs_drive_datatypes.h"

extern __thread char __usbhsfs_dev_path_buf[LIBUSBHSFS_MAX_PATH];

/// None of these functions are thread safe - make sure to (un)lock mutexes elsewhere.

/// Initializes filesystem contexts for the provided LUN context.
/// If this function succeeds, at least one filesystem will have been both mounted and registered as a devoptab virtual device.
bool usbHsFsMountInitializeLogicalUnitFileSystemContexts(UsbHsFsDriveLogicalUnitContext *lun_ctx);

/// Destroys all previously initialized filesystem contexts from the provided LUN context.
/// All related filesystems and devoptab virtual devices are unmounted and unregistered, respectively.
void usbHsFsMountDestroyLogicalUnitFileSystemContexts(UsbHsFsDriveLogicalUnitContext *lun_ctx);

/// Retires a devoptab virtual device after drive disconnection. The device remains registered
/// until all open file and directory handles are closed.
void usbHsFsMountRetireDevoptabDevice(UsbHsFsDriveLogicalUnitFileSystemContext *lun_fs_ctx);

/// Finalizes a retired devoptab device after its last open handle has been closed.
void usbHsFsMountFinalizeRetiredDevoptabDevice(UsbHsFsDriveLogicalUnitFileSystemContext *lun_fs_ctx);

/// Returns the total number of registered devoptab virtual devices.
u32 usbHsFsMountGetDevoptabDeviceCount(void);

/// Sets the devoptab device from the provided filesystem context as the default devoptab device.
/// Called by the chdir() function from devoptab interfaces.
bool usbHsFsMountSetDefaultDevoptabDevice(UsbHsFsDriveLogicalUnitFileSystemContext *lun_fs_ctx);

/// Returns a bitmask with the current filesystem mount flags.
u32 usbHsFsMountGetFileSystemMountFlags(void);

/// Takes an input bitmask with the desired filesystem mount flags, which will be used for all mount operations.
void usbHsFsMountSetFileSystemMountFlags(u32 flags);

#endif  /* __USBHSFS_MOUNT_H__ */
