"""Read which DLLs a Windows program needs, without running it."""
import struct

# Part of Windows itself. Everything else must be in the package.
SYSTEM_DLLS = {name + '.dll' for name in (
    'advapi32', 'avrt', 'bcrypt', 'cfgmgr32', 'comctl32', 'comdlg32', 'crypt32',
    'd3d9', 'd3d11', 'd3d12', 'ddraw', 'dinput8', 'dsound', 'dwmapi', 'dxgi',
    'gdi32', 'hid', 'imm32', 'kernel32', 'msvcrt', 'ntdll', 'ole32', 'oleaut32',
    'opengl32', 'rpcrt4', 'secur32', 'setupapi', 'shell32', 'shlwapi', 'user32',
    'uxtheme', 'version', 'winmm', 'winspool', 'ws2_32')}


def imported_dlls(path):
    data = path.read_bytes()
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    if data[pe:pe + 4] != b'PE\0\0':
        raise ValueError('This is not a Windows program: ' + str(path))
    section_count = struct.unpack_from('<H', data, pe + 6)[0]
    optional_size = struct.unpack_from('<H', data, pe + 20)[0]
    optional = pe + 24
    # The data directories start later in a 64 bit header.
    directories = optional + (112 if struct.unpack_from('<H', data, optional)[0] == 0x20B else 96)
    sections = [struct.unpack_from('<IIII', data, optional + optional_size + i * 40 + 8)
                for i in range(section_count)]

    def file_offset(rva):
        for virtual_size, virtual_address, raw_size, raw_offset in sections:
            if virtual_address <= rva < virtual_address + max(virtual_size, raw_size):
                return raw_offset + rva - virtual_address
        raise ValueError('Bad address in ' + str(path))

    table = struct.unpack_from('<I', data, directories + 8)[0]
    names = []
    if table:
        entry = file_offset(table)
        while True:
            name = struct.unpack_from('<I', data, entry + 12)[0]
            if not name:
                break
            start = file_offset(name)
            names.append(data[start:data.index(b'\0', start)].decode('ascii'))
            entry += 20
    return names


def missing_dlls(folder, programs):
    """Return the DLLs that the programs need and the folder does not have."""
    files = {item.name.lower(): item for item in folder.iterdir()}
    queue = list(programs)
    seen = set()
    missing = []
    while queue:
        for name in imported_dlls(files[queue.pop().lower()]):
            key = name.lower()
            if key in seen or key in SYSTEM_DLLS or key.startswith('api-ms-win-'):
                continue
            seen.add(key)
            if key in files:
                queue.append(key)
            else:
                missing.append(name)
    return missing
