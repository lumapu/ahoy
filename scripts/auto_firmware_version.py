# SPDX-License-Identifier: GPL-2.0-or-later
#
# Copyright (C) 2022 Thomas Basler and others
#

Import("env")

import gitInfo

def get_firmware_specifier_build_flag():
    info = gitInfo.getGitInfo()
    build_flag = "-D AUTO_GIT_HASH=\\\"" + info["sha"] + "\\\" "
    build_flag += "-DENV_NAME=\\\"" + env["PIOENV"] + "\\\" ";
    print ("Firmware Revision: " + info["repo"] + " " + gitInfo.refText(info) + " " + info["sha"])
    return (build_flag)

env.Append(
    BUILD_FLAGS=[get_firmware_specifier_build_flag()]
)
