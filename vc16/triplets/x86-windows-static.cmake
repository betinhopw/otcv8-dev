# Ethedor: mesmo triplet x86-windows-static do vcpkg, mas as bibliotecas miram o WINDOWS 7 (0x0601).
# Sem isso o vcpkg compila com o _WIN32_WINNT padrao do SDK (Windows 10) e o physfs 3.2 passa a chamar
# CreateFile2 (so existe do Windows 8 em diante): o client nao abria no Windows 7 ("ponto de entrada CreateFile2
# nao encontrado em KERNEL32.dll"). O workflow usa este arquivo com --overlay-triplets=vc16/triplets.
set(VCPKG_TARGET_ARCHITECTURE x86)
set(VCPKG_CRT_LINKAGE static)
set(VCPKG_LIBRARY_LINKAGE static)

set(VCPKG_C_FLAGS "/D_WIN32_WINNT=0x0601 /DWINVER=0x0601 /DNTDDI_VERSION=0x06010000")
set(VCPKG_CXX_FLAGS "/D_WIN32_WINNT=0x0601 /DWINVER=0x0601 /DNTDDI_VERSION=0x06010000 /DBOOST_USE_WINAPI_VERSION=0x0601")
