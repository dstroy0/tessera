# tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""cuda_compiler.py: the compiler of CUDA for a machine that has no toolkit, as a runner of the workflows has none.

    python utils/tools/cuda_compiler.py <version> <folder>

NVIDIA publishes each part of the toolkit as an archive, with a manifest that names the SHA-256 of each. The script
takes nvcc, its headers, its runtime, its code generator and the header of NVML. It checks each archive against the
manifest, and unpacks them into one folder. The folder then has the layout of a toolkit, and CUDA_PATH names it for the
build scripts."""

import hashlib
import io
import json
import os
import platform
import shutil
import sys
import tarfile
import urllib.request
import zipfile

SERVER = "https://developer.download.nvidia.com/compute/cuda/redist/"
PARTS = ("cuda_nvcc", "cuda_crt", "cuda_cudart", "libnvvm", "libnvptxcompiler", "cuda_nvml_dev")
SYSTEMS = {("Windows", "AMD64"): "windows-x86_64", ("Linux", "x86_64"): "linux-x86_64", ("Linux", "aarch64"): "linux-sbsa"}


def fetched(path):
    with urllib.request.urlopen(SERVER + path, timeout=300) as answer:
        return answer.read()


def unpacked(name, content, folder):
    """The archive `name` unpacked into `folder`, without its own top folder."""
    staged = folder + ".part"
    shutil.rmtree(staged, ignore_errors=True)
    if name.endswith(".zip"):
        with zipfile.ZipFile(io.BytesIO(content)) as archive:
            archive.extractall(staged)
    else:
        with tarfile.open(fileobj=io.BytesIO(content)) as archive:
            archive.extractall(staged, filter="data")
    for top in os.listdir(staged):
        shutil.copytree(os.path.join(staged, top), folder, dirs_exist_ok=True, symlinks=True)
    shutil.rmtree(staged)


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    version, folder = sys.argv[1], os.path.abspath(sys.argv[2])
    system = SYSTEMS.get((platform.system(), platform.machine()))
    if system is None:
        print("cuda_compiler: NVIDIA has no compiler for %s on %s" % (platform.system(), platform.machine()))
        return 1
    manifest = json.loads(fetched("redistrib_%s.json" % version))
    for part in PARTS:
        listed = manifest[part][system]
        content = fetched(listed["relative_path"])
        if hashlib.sha256(content).hexdigest() != listed["sha256"]:
            print("cuda_compiler: %s does not have the SHA-256 that the manifest names" % listed["relative_path"])
            return 1
        unpacked(listed["relative_path"], content, folder)
        print("  %s %s" % (part, manifest[part]["version"]))
    # the archives of Linux have their libraries in lib, and the profile of nvcc names lib64
    wide = os.path.join(folder, "lib64")
    if platform.system() == "Linux" and not os.path.lexists(wide):
        os.symlink("lib", wide)
    print("  the compiler is in %s" % folder)
    return 0


if __name__ == "__main__":
    sys.exit(main())
