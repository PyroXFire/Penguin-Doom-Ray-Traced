#pragma once

// PDRT Linux RTGL1 loader. Mirrors the Windows-only inline
// rgLoadLibraryAndCreate() in vs-shirokii/RTGL's <RTGL1/RTGL1.h>
// (LoadLibraryA + GetProcAddress) using dlopen/dlsym on
// "rt/bin/libRTGL1.so". Only used on Linux (HAVE_RT=1, !WIN32).
// RgInterface / PFN_rgCreateInstance come from <RTGL1/RTGL1.h>.

#include <dlfcn.h>

#include <cstring>
#include <string>

#if defined(__linux__)

// Loads libRTGL1.so, resolves rgCreateInstance, calls it to fill pOutInterface.
// Mirrors Windows rgLoadLibraryAndCreate semantics:
//   - version must equal RG_RTGL_VERSION_API
//   - sizeOfRgInterface must equal sizeof(RgInterface)
//   - pOverrideFolderPath is the "rt/" folder; binary path is
//     "<pOverrideFolderPath>bin[/debug]/libRTGL1.so"
// Returns RG_RESULT_* from <RTGL1/RTGL1.h>.
inline RgResult rgLoadLibraryAndCreateLinux(const RgInstanceCreateInfo* pInfo,
                                             bool useDebugBinary,
                                             const char* customBinaryPath,
                                             RgInterface* pOutInterface,
                                             void** pOutLib = nullptr)
{
    if (pOutLib)
    {
        *pOutLib = nullptr;
    }

    if (!pInfo || !pInfo->pOverrideFolderPath)
    {
        return RG_RESULT_WRONG_FUNCTION_ARGUMENT;
    }

    if (pInfo->version == nullptr || std::strcmp(pInfo->version, RG_RTGL_VERSION_API) != 0)
    {
        return RG_RESULT_WRONG_FUNCTION_ARGUMENT;
    }

    if (pInfo->sizeOfRgInterface != sizeof(RgInterface))
    {
        return RG_RESULT_WRONG_FUNCTION_ARGUMENT;
    }

    std::string libPath = pInfo->pOverrideFolderPath;
    libPath += customBinaryPath ? customBinaryPath
                                : useDebugBinary ? "bin/debug/libRTGL1.so"
                                                 : "bin/libRTGL1.so";

    void* lib = dlopen(libPath.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!lib)
    {
        return RG_RESULT_CANT_FIND_DYNAMIC_LIBRARY;
    }

    auto createFunc = reinterpret_cast<PFN_rgCreateInstance>(dlsym(lib, "rgCreateInstance"));

    if (!createFunc)
    {
        dlclose(lib);
        return RG_RESULT_CANT_FIND_ENTRY_FUNCTION_IN_DYNAMIC_LIBRARY;
    }

    if (pOutLib)
    {
        *pOutLib = lib;
    }

    return createFunc(pInfo, pOutInterface);
}

// Destroy instance + dlclose. Safe to call with nullptr/zeroed args.
inline RgResult rgDestroyAndUnloadLibraryLinux(RgInterface* pInterface, void* lib)
{
    if (!pInterface || !lib)
    {
        return RG_RESULT_SUCCESS;
    }

    const RgResult r = pInterface->rgDestroyInstance();
    std::memset(pInterface, 0, sizeof(*pInterface));
    dlclose(lib);
    return r;
}

#endif // __linux__
