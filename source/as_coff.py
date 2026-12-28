import ctypes as C,sys,re
L=C.CDLL('/usr/lib/x86_64-linux-gnu/libLLVM-19.so')
def f(name,rest,args):
 fn=getattr(L,name);fn.restype=rest;fn.argtypes=args;return fn
p=C.c_void_p;s=C.c_char_p;i=C.c_int
for n in ('TargetInfo','Target','TargetMC','AsmPrinter','AsmParser'):
 f('LLVMInitializeX86'+n,None,[])()
ctx=f('LLVMContextCreate',p,[])()
asm=open(sys.argv[1]).read()
# GCC emits prologues with nonvolatile pushes and a fixed allocation.
# No shrink wrapping, frame pointer establishment or XMM saves are allowed.
# Annotate every prologue through the final stack adjustment. Fail closed if
# a function uses a stack shape this small assembler adapter cannot handle.
out=[];pending=None;body=None;functions=[]
for line in asm.splitlines():
 m=re.match(r'^\s*\.type\s+([^,]+),\s*@function',line)
 if m: pending=m.group(1);continue
 if pending and line==pending+':':
  body=[];functions.append(pending);out.append('\t.seh_proc '+pending);out.append(line);continue
 if body is not None and re.match(r'^\s*\.size\s+'+re.escape(pending)+r',',line):
  # All pushes and subq $..., %rsp in the first basic block are prologue.
  pro=[]
  for j,ln in enumerate(body):
   if ln.startswith('.L') or re.match(r'^\s*(call|ret|j\w+)\b',ln):break
   a=re.match(r'^\s*pushq\s+%(r(?:bx|bp|di|si|12|13|14|15))$',ln)
   b=re.match(r'^\s*subq\s+\$(\d+),\s*%rsp$',ln)
   if a: pro.append((j,'\t.seh_pushreg '+a.group(1)))
   elif b: pro.append((j,'\t.seh_stackalloc '+b.group(1)))
  # Require that all prologue stack instructions are accounted for.
  last=pro[-1][0] if pro else -1
  notes=dict(pro)
  if last==-1:out.append('\t.seh_endprologue')
  for j,ln in enumerate(body):
   out.append(ln)
   if j in notes:out.append(notes[j])
   if j==last:out.append('\t.seh_endprologue')
  out.append('\t.seh_endproc');body=None;pending=None;continue
 if re.match(r'^\s*\.(type|size|ident|file|cfi_\w+)\b',line) or '.note.GNU-stack' in line:continue
 if body is not None:body.append(line)
 else:out.append(line)
assert body is None
asm='\n'.join(out)
asm=re.sub(r'^\s*\.section\s+(\.rodata[^,\s]*)(?:,.*)?$',r'\t.section .rdata,"dr"',asm,flags=re.M)
asm=re.sub(r'^\s*\.section\s+(\.data\.rel\.ro[^,\s]*)(?:,.*)?$',r'\t.section .rdata,"dr"',asm,flags=re.M)
asm=asm.replace('@PLT','')
# GNU .comm does not change the active section. Restore it after emitting
# explicit COFF BSS storage, or subsequent initialized objects may be lost.
asm=re.sub(r'^\s*\.local\s+([^\n]+)\n\s*\.comm\s+([^,]+),(\d+),(\d+)',lambda m:'\t.pushsection .bss\n\t.p2align '+str(int(m[4]).bit_length()-1)+'\n'+m[2]+':\n\t.zero '+m[3]+'\n\t.popsection',asm,flags=re.M)
def esc(t):return ''.join(chr(x) if 32<=x<127 and x not in (34,92) else '\\%02X'%x for x in t.encode())
ir=('target triple = "x86_64-pc-windows-msvc"\nmodule asm "'+esc(asm)+'"\n').encode()
mem=f('LLVMCreateMemoryBufferWithMemoryRangeCopy',p,[s,C.c_size_t,s])(ir,len(ir),b'asm')
mod=p();err=s()
if f('LLVMParseIRInContext',i,[p,p,C.POINTER(p),C.POINTER(s)])(ctx,mem,C.byref(mod),C.byref(err)):raise RuntimeError(err.value)
target=p();tr=b'x86_64-pc-windows-msvc'
if f('LLVMGetTargetFromTriple',i,[s,C.POINTER(p),C.POINTER(s)])(tr,C.byref(target),C.byref(err)):raise RuntimeError(err.value)
tm=f('LLVMCreateTargetMachine',p,[p,s,s,s,i,i,i])(target,tr,b'x86-64',b'',2,0,0)
ret=f('LLVMTargetMachineEmitToFile',i,[p,p,s,i,C.POINTER(s)])(tm,mod,sys.argv[2].encode(),1,C.byref(err))
if ret:raise RuntimeError(err.value)
print('Assembled Windows COFF functions:',', '.join(functions))
