"""Audit all ReflectDamage 0.3.0 entry detours against the installed runtime."""
import hashlib,json,pathlib,struct,sys,re
root=pathlib.Path(__file__).resolve().parents[3]
sys.path.insert(0,str(root/'work/python'))
import pefile,capstone
exe=pathlib.Path(r'G:\SteamLibrary\steamapps\common\Fallout 4\Fallout4.exe')
db=pathlib.Path(r'G:\Modding\MO2\mods\Address Library 1.11.240\F4SE\Plugins\version-1-11-240-0.bin')
raw=exe.read_bytes();pe=pefile.PE(data=raw,fast_load=True);base=pe.OPTIONAL_HEADER.ImageBase
database=db.read_bytes();count=struct.unpack_from('<Q',database)[0];assert len(database)==8+count*16
ids=dict(struct.iter_unpack('<QQ',database[8:]));cs=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_64);cs.detail=True
hooks=[]
for id,rva,signature,name in [
 (2230987,0xCC9B70,'48 89 5c 24 18 48 89 6c 24 20 57 41 56 41 57','actor value damage commit'),
 (2229715,0xC61800,'48 89 5c 24 10 48 89 74 24 18 57 48 83 ec 40','actor death request'),
 (2230339,0xCA00C0,'44 88 4c 24 20 48 89 54 24 10 55 53 56 48 8d ac 24 a0 fc ff ff','PlayerCharacter::KillImpl')]:
 expected=bytes.fromhex(signature);assert ids[id]==rva and pe.get_data(rva,len(expected))==expected
 instructions=list(cs.disasm(expected,base+rva));assert sum(i.size for i in instructions)==len(expected)
 assert all(i.mnemonic in ['mov','push','sub','lea'] for i in instructions)
 assert not any(op.type==capstone.x86.X86_OP_MEM and op.mem.base==capstone.x86.X86_REG_RIP for i in instructions for op in i.operands)
 hooks.append(dict(name=name,id=id,rva=hex(rva),copiedBytes=len(expected),signature=signature,instructions=[i.mnemonic+' '+i.op_str for i in instructions],relocationFree=True))
assert struct.unpack('<Q',pe.get_data(ids[1455516]+0x117*8,8))[0]==base+ids[2230339]
# Existing native health-damage callback routes lethal damage to this death request.
i=next(cs.disasm(pe.get_data(0xCD2B38,5),base+0xCD2B38));assert i.mnemonic=='call' and int(i.op_str,16)==base+ids[2229715]
# Native hit processing also commits body-part condition through the shared hook.
i=next(cs.disasm(pe.get_data(0xCD3709,5),base+0xCD3709));assert i.mnemonic=='call' and int(i.op_str,16)==base+ids[2230987]
settings={}
for name in ['fPowerArmorPCArmorDamageMultiplier','fPowerArmorNPCArmorDamageMultiplier']:
 offset=raw.index(name.encode()+b'\0');nameRva=pe.get_rva_from_offset(offset);needle=struct.pack('<Q',base+nameRva)
 at=raw.index(needle);keyRva=pe.get_rva_from_offset(at);valueRva=keyRva-8
 settings[name]={'objectRVA':hex(keyRva-16),'valueRVA':hex(valueRva),'executableDefault':struct.unpack('<f',pe.get_data(valueRva,4))[0]}
result=dict(runtime='1.11.240.0',executableSha256=hashlib.sha256(raw).hexdigest(),addressLibrarySha256=hashlib.sha256(database).hexdigest(),hooks=hooks,trampolineBytes=93,trampolineCapacity=128,playerKillVtableSlot='0x117',healthDeathCallRVA='0xCD2B38',limbCommitCallRVA='0xCD3709',settings=settings,result='PASS')
out=root/'outputs/ReflectDamage/verification/protection-upgrade/hook-audit.json';out.write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
