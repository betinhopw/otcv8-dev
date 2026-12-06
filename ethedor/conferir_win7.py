# Ethedor: confere se o .exe ainda abre no Windows 7 (le a tabela de importacao do PE, sem dependencias).
# Uso: python ethedor/conferir_win7.py otclient_dx.exe otclient_gl.exe [--ucrt PASTA_DLLs_x86]
# Reprova (sai com 1) se:
#  - importar de KERNEL32/KERNELBASE uma funcao que so existe do Windows 8 em diante (lista abaixo);
#  - importar de uma DLL api-ms-win-core-* uma funcao que a copia dessa DLL no redistribuivel da UCRT (a mesma
#    que o Windows 7 instala junto com o Visual C++, sem ela o client nem abre) nao exporta.
import os, struct, sys, glob

WIN8_MAIS = {
    'CreateFile2', 'CopyFile2', 'GetSystemTimePreciseAsFileTime', 'GetOverlappedResultEx',
    'GetCurrentThreadStackLimits', 'SetThreadInformation', 'GetThreadInformation', 'GetProcessMitigationPolicy',
    'SetProcessMitigationPolicy', 'CreateFileMappingFromApp', 'MapViewOfFileFromApp', 'PrefetchVirtualMemory',
    'GetFirmwareType', 'WaitOnAddress', 'WakeByAddressSingle', 'WakeByAddressAll', 'GetCurrentPackageId',
    'GetCurrentPackageFullName', 'GetPackageFamilyName', 'InitializeSynchronizationBarrier',
    'EnterSynchronizationBarrier', 'DeleteSynchronizationBarrier', 'GetSystemTimeAdjustmentPrecise',
    'SetDefaultDllDirectories', 'AddDllDirectory', 'RemoveDllDirectory', 'CreateDirectoryFromAppW',
    'CreateFileFromAppW', 'DeleteFileFromAppW', 'GetFileAttributesExFromAppW', 'SetThreadDescription',
    'GetThreadDescription', 'VirtualAlloc2', 'MapViewOfFile3', 'GetSystemCpuSetInformation', 'SetThreadSelectedCpuSets',
    'GetProcessDefaultCpuSets', 'QueryUnbiasedInterruptTimePrecise', 'QueryInterruptTimePrecise', 'GetTempPath2W',
    'GetTempPath2A', 'CreateThreadpoolWaitEx', 'GetSystemFirmwareTable2', 'DiscardVirtualMemory', 'OfferVirtualMemory',
    'ReclaimVirtualMemory', 'GetLogicalProcessorInformationEx2',
}


def importacoes(caminho):
    d = open(caminho, 'rb').read()
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    nsec = struct.unpack_from('<H', d, pe + 6)[0]
    optsz = struct.unpack_from('<H', d, pe + 20)[0]
    opt = pe + 24
    magic = struct.unpack_from('<H', d, opt)[0]
    dd = opt + (96 if magic == 0x10b else 112)
    secs = [struct.unpack_from('<8sIIII', d, opt + optsz + i * 40) for i in range(nsec)]

    def off(rva):
        for _, vs, va, rs, rp in secs:
            if va <= rva < va + max(vs, rs):
                return rva - va + rp
        raise ValueError('rva fora das secoes: %x' % rva)

    def cstr(o):
        return d[o:d.index(b'\0', o)].decode('latin1')

    return d, dd, off, cstr, magic


def lista_importacoes(caminho):
    d, dd, off, cstr, magic = importacoes(caminho)
    out = {}
    imp_rva = struct.unpack_from('<I', d, dd + 8)[0]
    o = off(imp_rva)
    w = 4 if magic == 0x10b else 8
    flag = 1 << (31 if w == 4 else 63)
    while True:
        ilt, _, _, nome, iat = struct.unpack_from('<IIIII', d, o)
        if not nome:
            break
        t = off(ilt or iat)
        funcs = []
        while True:
            v = struct.unpack_from('<I' if w == 4 else '<Q', d, t)[0]
            if not v:
                break
            funcs.append('#%d' % (v & 0xffff) if v & flag else cstr(off(v & 0x7fffffff) + 2))
            t += w
        out.setdefault(cstr(off(nome)), []).extend(funcs)
        o += 20
    return out


def lista_exportacoes(caminho):
    d, dd, off, cstr, _ = importacoes(caminho)
    erva = struct.unpack_from('<I', d, dd)[0]
    if not erva:
        return set()
    o = off(erva)
    nnomes = struct.unpack_from('<I', d, o + 24)[0]
    anm = struct.unpack_from('<I', d, o + 32)[0]
    return {cstr(off(struct.unpack_from('<I', d, off(anm) + 4 * i)[0])) for i in range(nnomes)}


def pasta_ucrt():
    base = os.path.join(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'), 'Windows Kits', '10', 'Redist')
    achadas = sorted(glob.glob(os.path.join(base, '*', 'ucrt', 'DLLs', 'x86')))
    return achadas[-1] if achadas else None


def main():
    args = sys.argv[1:]
    ucrt = None
    if '--ucrt' in args:
        i = args.index('--ucrt')
        ucrt = args[i + 1]
        del args[i:i + 2]
    ucrt = ucrt or pasta_ucrt()
    if not ucrt:
        print('AVISO: redistribuivel da UCRT nao encontrado; so a lista de funcoes do Windows 8+ sera conferida')
    ruins = 0
    for exe in args:
        imp = lista_importacoes(exe)
        for dll, funcs in sorted(imp.items()):
            baixo = dll.lower()
            if baixo in ('kernel32.dll', 'kernelbase.dll'):
                for f in funcs:
                    if f in WIN8_MAIS:
                        print('ERRO %s: %s!%s so existe do Windows 8 em diante' % (exe, dll, f))
                        ruins += 1
            elif baixo.startswith('api-ms-win-core-'):
                copia = os.path.join(ucrt, dll) if ucrt else None
                if copia and not os.path.exists(copia):
                    print('ERRO %s: %s nao vem no redistribuivel da UCRT (nao existe no Windows 7)' % (exe, dll))
                    ruins += 1
                    continue
                exportadas = lista_exportacoes(copia) if copia else set()
                for f in funcs:
                    if f in WIN8_MAIS or (copia and f not in exportadas):
                        print('ERRO %s: %s!%s nao existe no Windows 7' % (exe, dll, f))
                        ruins += 1
        print('%s: %d DLLs, %d funcoes importadas conferidas' % (exe, len(imp), sum(len(v) for v in imp.values())))
    if ruins:
        print('REPROVADO: %d importacao(oes) que nao abrem no Windows 7' % ruins)
        return 1
    print('OK: abre no Windows 7 (com a UCRT/Visual C++ instalados)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
