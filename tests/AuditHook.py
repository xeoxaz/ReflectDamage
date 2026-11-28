"""Audit the exact Fallout 4 1.11.240.0 hook. Requires pefile and capstone."""
import hashlib, json, pathlib, struct, sys
project = pathlib.Path(__file__).resolve().parents[1]
workspace = project.parent.parent
sys.path.insert(0, str(workspace / 'work/python'))
import capstone, pefile
exe = pathlib.Path(r'G:\SteamLibrary\steamapps\common\Fallout 4\Fallout4.exe')
database = pathlib.Path(r'G:\Modding\MO2\mods\Address Library 1.11.240\F4SE\Plugins\version-1-11-240-0.bin')
raw = database.read_bytes()
count, = struct.unpack_from('<Q', raw)
assert len(raw) == 8 + count * 16
entries = dict(struct.iter_unpack('<QQ', raw[8:]))
pe = pefile.PE(str(exe), fast_load=True)
base = pe.OPTIONAL_HEADER.ImageBase
rva = entries[2230987]
expected = bytes.fromhex('48 89 5c 24 18 48 89 6c 24 20 57 41 56 41 57')
assert rva == 0xCC9B70 and pe.get_data(rva, 15) == expected
cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
cs.detail = True
instructions = list(cs.disasm(expected, base+rva))
assert sum(i.size for i in instructions) == 15
assert all(i.mnemonic in ('mov', 'push') for i in instructions)
assert not any(op.type == capstone.x86.X86_OP_MEM and op.mem.base == capstone.x86.X86_REG_RIP
               for i in instructions for op in i.operands)
write = next(cs.disasm(pe.get_data(0xCC9CA7, 16), base+0xCC9CA7))
notify = next(cs.disasm(pe.get_data(0xCC9D92, 16), base+0xCC9D92))
assert write.mnemonic == 'movss' and '[rbp + rbx*4]' in write.op_str
assert notify.mnemonic == 'call' and '0x880' in notify.op_str
result = dict(runtime='1.11.240.0', executableSha256=hashlib.sha256(exe.read_bytes()).hexdigest(),
    addressLibrarySha256=hashlib.sha256(raw).hexdigest(), addressLibraryID=2230987,
    hookRVA=hex(rva), copiedPrologue=expected.hex(' '),
    instructions=[f'{i.mnemonic} {i.op_str}' for i in instructions],
    noRelocatedInstructions=True, healthWriteRVA=hex(0xCC9CA7), deathNotificationRVA=hex(0xCC9D92),
    result='PASS')
output = project / 'verification/damage-shield/hook-audit.json'
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text(json.dumps(result, indent=2)+'\n')
print(json.dumps(result, indent=2))
