# pm32_mem_access (dynarec_validate.c): loads and stores of every size and
# kind the recompiler emits, where the memory routines' fast path applies and
# everywhere it does not. Loaded at 0x100000 with paging on (16 MB identity
# map, page table entries at 0x21000 + (linear >> 12) * 4) and the #PF
# handler below in the IDT. Six iterations: the code is compiled on the
# second and runs compiled from the third; P3 and P4 fault in the last two.
#
#   D1 0x380000, D2 0x381000   data; D1 is only read, D2 is at 0x38c000
#                              (an access across D1/D2 made through the
#                              lookup of D1 finds other bytes)
#   P3 0x382000                not present in iterations 4-5 (brk3)
#   P4 0x383000                read-only in iterations 4-5, CR0.WP set (brk4)
#   E1 0x386000, E2 0x387000   stores across their boundary; E2 is at 0x38e000
#   X  0x1c0000-0x1c1000, 0x700000-0x703000
#                              read and written first in each iteration, at
#                              other addresses (a table entry from the page
#                              number of D1 or D2 shifted by 11 or 13 instead
#                              of 12 is one of these, and moves the access)
#   L5 0x800000, L6 0x801000   moved between A 0x384000 and B 0x385000 with
#                              a CR3 load and with INVLPG
#   MM 0xf00000                a device at 0xfe000000 (read/write handlers;
#                              +0x100 counts reads, +0x104 writes)
#   C  0x101000                code the loop patches
#   output 0x200000: +0x000 loads, +0x040 D2 0xfc0-0xfff, +0x080 E1/E2
#   boundary, +0x090 x87 and P3/P4 loads, +0x100 device, +0x140 patched code,
#   +0x0a8 X (0), +0x180 L5/L6, +0x1c0 MMX, +0x1fc #PF log pointer, +0x200 #PF log
#   (error code, EIP, CR2, D2 0xffc at the fault); 0x201000 P3/P4 entries
#   this iteration, 0x201008 MMX present (set up)
.intel_syntax noprefix
.code32
.text
start:
 mov eax,cr0
 or eax,0x10000
 mov cr0,eax
 finit
 mov dword ptr [0x2001fc],0x200200
 mov esi,0x380000
 xor ebp,ebp
iter:
 mov eax,0x382007
 mov ebx,0x383007
 cmp ebp,4
 jb 1f
 mov eax,0x382006
 mov ebx,0x383005
1:
 mov [0x201000],eax
 mov [0x201004],ebx
 xor eax,eax
 or eax,[0x1c0000]
 mov [0x1c0004],eax
 or eax,[0x1c1000]
 mov [0x1c1004],eax
 or eax,[0x700000]
 mov [0x700004],eax
 or eax,[0x701000]
 mov [0x701004],eax
 or eax,[0x702000]
 mov [0x702004],eax
 or eax,[0x703000]
 mov [0x703004],eax
 mov [0x2000a8],eax

# loads: aligned at the end of the page, misaligned, across D1/D2
 mov eax,[esi+0xffc]
 mov [0x200000],eax
 mov bx,[esi+0xffe]
 mov [0x200004],bx
 mov cl,[esi+0xfff]
 mov [0x200006],cl
 mov dh,[esi+0xffd]
 mov [0x200007],dh
 fld dword ptr [esi+0xff8]
 fstp qword ptr [0x200008]
 fld qword ptr [esi+0xff0]
 fstp qword ptr [0x200010]
 mov eax,[esi+0x101]
 mov [0x200018],eax
 mov ax,[esi+0x203]
 mov [0x20001c],ax
 fld qword ptr [esi+0x30c]
 fstp qword ptr [0x200020]
 mov eax,[esi+0xffe]
 mov [0x200028],eax
 mov ax,[esi+0xfff]
 mov [0x20002c],ax
 fld qword ptr [esi+0xffc]
 fstp qword ptr [0x200030]
 mov eax,[0x380ff8]
 mov [0x200038],eax
 movzx ecx,byte ptr [esi+0x7ff]
 add ecx,ebp
 mov [0x20003c],ecx

# stores: at the end of D2, of every kind, then misaligned
 lea ebx,[ebp*4+0x11223344]
 mov edx,ebx
 not edx
 mov edi,0x381000
 fld qword ptr [esi+0xff0]
 fst qword ptr [edi+0xff8]
 fst dword ptr [edi+0xff4]
 mov [edi+0xffc],ebx
 mov [edi+0xffe],dx
 mov [edi+0xfff],bh
 mov byte ptr [edi+0xfef],0x77
 mov word ptr [edi+0xfec],0x1234
 mov dword ptr [edi+0xfe8],0xcafebabe
 mov dword ptr [edi+0xfe4],0
 mov [0x381fe0],edx
 mov [edi+0xfdd],ebx
 mov [edi+0xfdb],dx
 mov [edi+0xfc1],dl
 fstp dword ptr [edi+0xfd1]
# across E1/E2
 fld qword ptr [esi+0x30c]
 fstp qword ptr [0x386ffb]
 mov [0x386ffd],ebx
 mov [0x386fff],dx

# P3 not present, P4 read-only from iteration 3: each access faults there,
# and the handler makes the page present and writable for its rerun
 mov edi,0x382000
 call brk3
 mov ecx,[edi+0x10]
 mov [0x200090],ecx
 call brk3
 add ebx,3
 mov [edi+0x20],ebx
 call brk3
 mov [edi+0x31],bh
 call brk3
 mov cx,[edi+0x42]
 mov [0x200094],cx
 call brk3
 mov word ptr [edi+0x54],0x1234
 call brk3
 fld qword ptr [edi+0x60]
 fstp qword ptr [0x200098]
 fld1
 call brk3
 fstp dword ptr [edi+0x70]
# across D2/P3: nothing may be written in D2 before the fault
 mov dword ptr [0x381ffc],0xa5a5a5a5
 call brk3
 mov eax,edx
 mov [0x381ffe],eax
 call brk3
 mov eax,[0x381ffd]
 mov [0x2000a0],eax
 call brk4
 mov [0x383080],ebx
 call brk4
 mov byte ptr [0x383091],0x5c
 mov eax,[0x383090]
 mov [0x2000a4],eax

# the device: handlers on every access, each made once
 mov edi,0xf00000
 mov eax,[edi+0x10]
 mov [0x200100],eax
 mov ax,[edi+0x12]
 mov [0x200104],ax
 mov al,[edi+0x13]
 mov [0x200106],al
 lea eax,[ebp+0x40302010]
 mov [edi+0x20],eax
 mov [edi+0x24],ax
 mov [edi+0x27],ah
 mov dword ptr [edi+0x28],0x0badf00d
 mov eax,[edi+0x20]
 mov [0x200108],eax
 mov eax,[edi+0x24]
 mov [0x20010c],eax
 mov eax,[edi+0x28]
 mov [0x200110],eax
 mov eax,[edi+0x100]
 mov [0x200114],eax
 mov eax,[edi+0x100]
 add [0x200118],eax

# stores into the page of code it calls, and next to the loop's own code
 lea ebx,[ebp*8+0x01020304]
 mov [0x101004],ebx
 call smc1
 mov [0x200140],eax
 xor byte ptr [0x10100f],0x28
 mov word ptr [0x101010],bp
 mov eax,1000
 call smc2
 mov [0x200144],eax
 mov edi,0x101004
 mov [edi],bh
 call smc1
 mov [0x200148],eax
 mov [0x100f00],ebx
 mov ecx,[0x100f00]
 mov [0x20014c],ecx

# L5 to A or B with a CR3 load, L6 to B or A with INVLPG, each after an
# access through the old entries
 mov eax,[0x800010]
 mov [0x800010],eax
 mov eax,ebp
 and eax,1
 shl eax,12
 add eax,0x384007
 mov [0x23000],eax
 mov eax,cr3
 mov cr3,eax
 lea ebx,[ebp+0x5000]
 mov [0x800040],ebx
 mov ecx,[0x800040]
 mov [0x200180],ecx
 mov eax,[0x801010]
 mov [0x801010],eax
 mov eax,ebp
 and eax,1
 xor eax,1
 shl eax,12
 add eax,0x384007
 mov [0x23004],eax
 invlpg [0x801000]
 lea ebx,[ebp+0x6000]
 mov [0x801080],ebx
 mov ecx,[0x801080]
 mov [0x200184],ecx

 cmp dword ptr [0x201008],0
 je 2f
 movq mm0,[esi+0xff8]
 movq [0x2001c0],mm0
 movq mm1,[esi+0xffc]
 movq [0x2001c8],mm1
 movq mm2,[esi+0x105]
 movq [0x2001d0],mm2
 paddd mm0,mm1
 movq [0x381fc8],mm0
 movq [0x381fc3],mm2
 movq [0x387003],mm0
 mov edi,0x382000
 call brk3
 movq mm3,[edi+0x88]
 movq [0x2001d8],mm3
 call brk3
 movq [edi+0x90],mm0
 emms
2:
 inc ebp
 cmp ebp,6
 jb iter

 cld
 mov esi,0x381fc0
 mov edi,0x200040
 mov ecx,16
 rep movsd
 mov esi,0x386ff8
 mov ecx,4
 rep movsd
 mov eax,[0x384040]
 mov [0x200188],eax
 mov eax,[0x385040]
 mov [0x20018c],eax
 mov eax,[0x384080]
 mov [0x200190],eax
 mov eax,[0x385080]
 mov [0x200194],eax
 mov edi,0xf00000
 mov eax,[edi+0x104]
 mov [0x20011c],eax
 xor eax,eax
 out 0xf0,al
 hlt

brk3:
 mov eax,[0x201000]
 mov [0x21e08],eax
 invlpg [0x382000]
 ret
brk4:
 mov eax,[0x201004]
 mov [0x21e0c],eax
 invlpg [0x383000]
 ret

# #PF: log it, make the page of CR2 and the next one present and writable,
# run the instruction again
.org 0xc00
pf:
 push eax
 push edx
 mov edx,[0x2001fc]
 mov eax,[esp+8]
 mov [edx],eax
 mov eax,[esp+12]
 mov [edx+4],eax
 mov eax,cr2
 mov [edx+8],eax
 mov eax,[0x381ffc]
 mov [edx+12],eax
 add edx,16
 mov [0x2001fc],edx
 mov edx,cr2
 shr edx,12
 or dword ptr [0x21000+edx*4],3
 or dword ptr [0x21004+edx*4],3
 mov edx,cr2
 invlpg [edx]
 add edx,0x1000
 invlpg [edx]
 pop edx
 pop eax
 add esp,4
 iretd

.org 0xf00
codedata: # 0x100f00
 .long 0

.org 0x1003
smc1:
 mov eax,0x11111111
 ret
.org 0x100f
smc2:
 add eax,0x00070000
 ret
