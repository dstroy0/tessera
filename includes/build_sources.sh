#!/usr/bin/env bash
# tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# build_sources.sh: a script sources it for the sources and the words of its program. The file exact_types.sh of base
# tells what each list is for.
#
#     source includes/build_sources.sh
if [ -z "${TESSERA_BUILD_TOP:-}" ]; then
    TESSERA_BUILD_TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
    # the objects go into the build folder of tessera, and the cache of the objects follows its headers
    SHARED_OBJECTS_TOP="$TESSERA_BUILD_TOP"
    FILE_DEFS_OWN_FOLDERS=(-I "$TESSERA_BUILD_TOP/includes")
    source "$TESSERA_BUILD_TOP/deps/base/includes/base/exact_types/exact_types.sh"
    source "$TESSERA_BUILD_TOP/includes/compute/tessera/tessera_sources.sh"
fi
