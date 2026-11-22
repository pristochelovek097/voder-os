
userspace/init.elf:     file format elf64-x86-64


Disassembly of section .text:

0000000000400000 <print>:
  400000:	80 3f 00             	cmpb   $0x0,(%rdi)
  400003:	49 89 f9             	mov    %rdi,%r9
  400006:	74 38                	je     400040 <print+0x40>
  400008:	31 c0                	xor    %eax,%eax
  40000a:	66 0f 1f 44 00 00    	nopw   0x0(%rax,%rax,1)
  400010:	48 83 c0 01          	add    $0x1,%rax
  400014:	41 80 3c 01 00       	cmpb   $0x0,(%r9,%rax,1)
  400019:	75 f5                	jne    400010 <print+0x10>
  40001b:	49 89 c0             	mov    %rax,%r8
  40001e:	41 ba 01 00 00 00    	mov    $0x1,%r10d
  400024:	4c 89 d0             	mov    %r10,%rax
  400027:	4c 89 d7             	mov    %r10,%rdi
  40002a:	4c 89 ce             	mov    %r9,%rsi
  40002d:	4c 89 c2             	mov    %r8,%rdx
  400030:	0f 05                	syscall
  400032:	49 89 c2             	mov    %rax,%r10
  400035:	c3                   	ret
  400036:	66 2e 0f 1f 84 00 00 	cs nopw 0x0(%rax,%rax,1)
  40003d:	00 00 00 
  400040:	45 31 c0             	xor    %r8d,%r8d
  400043:	eb d9                	jmp    40001e <print+0x1e>
  400045:	66 66 2e 0f 1f 84 00 	data16 cs nopw 0x0(%rax,%rax,1)
  40004c:	00 00 00 00 

0000000000400050 <_start>:
  400050:	55                   	push   %rbp
  400051:	bf 3b 02 40 00       	mov    $0x40023b,%edi
  400056:	53                   	push   %rbx
  400057:	48 83 ec 48          	sub    $0x48,%rsp
  40005b:	e8 a0 ff ff ff       	call   400000 <print>
  400060:	bf 52 02 40 00       	mov    $0x400252,%edi
  400065:	e8 96 ff ff ff       	call   400000 <print>
  40006a:	45 31 c0             	xor    %r8d,%r8d
  40006d:	41 b9 05 00 00 00    	mov    $0x5,%r9d
  400073:	4c 89 c8             	mov    %r9,%rax
  400076:	4c 89 c7             	mov    %r8,%rdi
  400079:	4c 89 c6             	mov    %r8,%rsi
  40007c:	4c 89 c2             	mov    %r8,%rdx
  40007f:	0f 05                	syscall
  400081:	49 89 c0             	mov    %rax,%r8
  400084:	4d 85 c0             	test   %r8,%r8
  400087:	0f 84 a9 00 00 00    	je     400136 <_start+0xe6>
  40008d:	0f 8e 9e 01 00 00    	jle    400231 <_start+0x1e1>
  400093:	4c 89 c1             	mov    %r8,%rcx
  400096:	be 01 00 00 00       	mov    $0x1,%esi
  40009b:	4c 8d 4c 24 1f       	lea    0x1f(%rsp),%r9
  4000a0:	49 b8 cd cc cc cc cc 	movabs $0xcccccccccccccccd,%r8
  4000a7:	cc cc cc 
  4000aa:	66 66 2e 0f 1f 84 00 	data16 cs nopw 0x0(%rax,%rax,1)
  4000b1:	00 00 00 00 
  4000b5:	66 66 2e 0f 1f 84 00 	data16 cs nopw 0x0(%rax,%rax,1)
  4000bc:	00 00 00 00 
  4000c0:	48 89 c8             	mov    %rcx,%rax
  4000c3:	49 f7 e0             	mul    %r8
  4000c6:	48 89 c8             	mov    %rcx,%rax
  4000c9:	48 c1 ea 03          	shr    $0x3,%rdx
  4000cd:	48 8d 3c 92          	lea    (%rdx,%rdx,4),%rdi
  4000d1:	48 01 ff             	add    %rdi,%rdi
  4000d4:	48 29 f8             	sub    %rdi,%rax
  4000d7:	48 89 f7             	mov    %rsi,%rdi
  4000da:	83 c0 30             	add    $0x30,%eax
  4000dd:	41 88 04 31          	mov    %al,(%r9,%rsi,1)
  4000e1:	48 89 c8             	mov    %rcx,%rax
  4000e4:	48 83 c6 01          	add    $0x1,%rsi
  4000e8:	48 89 d1             	mov    %rdx,%rcx
  4000eb:	48 83 f8 09          	cmp    $0x9,%rax
  4000ef:	7f cf                	jg     4000c0 <_start+0x70>
  4000f1:	48 63 c7             	movslq %edi,%rax
  4000f4:	8d 4f ff             	lea    -0x1(%rdi),%ecx
  4000f7:	89 fe                	mov    %edi,%esi
  4000f9:	49 89 e1             	mov    %rsp,%r9
  4000fc:	48 8d 54 04 20       	lea    0x20(%rsp,%rax,1),%rdx
  400101:	48 8d 7c 0c 01       	lea    0x1(%rsp,%rcx,1),%rdi
  400106:	48 89 e0             	mov    %rsp,%rax
  400109:	66 66 2e 0f 1f 84 00 	data16 cs nopw 0x0(%rax,%rax,1)
  400110:	00 00 00 00 
  400114:	66 66 2e 0f 1f 84 00 	data16 cs nopw 0x0(%rax,%rax,1)
  40011b:	00 00 00 00 
  40011f:	90                   	nop
  400120:	0f b6 4a ff          	movzbl -0x1(%rdx),%ecx
  400124:	48 83 c0 01          	add    $0x1,%rax
  400128:	48 83 ea 01          	sub    $0x1,%rdx
  40012c:	88 48 ff             	mov    %cl,-0x1(%rax)
  40012f:	48 39 f8             	cmp    %rdi,%rax
  400132:	75 ec                	jne    400120 <_start+0xd0>
  400134:	eb 0c                	jmp    400142 <_start+0xf2>
  400136:	c6 04 24 30          	movb   $0x30,(%rsp)
  40013a:	be 01 00 00 00       	mov    $0x1,%esi
  40013f:	49 89 e1             	mov    %rsp,%r9
  400142:	48 63 c6             	movslq %esi,%rax
  400145:	83 c6 01             	add    $0x1,%esi
  400148:	41 ba 01 00 00 00    	mov    $0x1,%r10d
  40014e:	c6 04 04 0a          	movb   $0xa,(%rsp,%rax,1)
  400152:	4c 63 c6             	movslq %esi,%r8
  400155:	4c 89 d0             	mov    %r10,%rax
  400158:	4c 89 d7             	mov    %r10,%rdi
  40015b:	4c 89 ce             	mov    %r9,%rsi
  40015e:	4c 89 c2             	mov    %r8,%rdx
  400161:	0f 05                	syscall
  400163:	49 89 c2             	mov    %rax,%r10
  400166:	bf 58 02 40 00       	mov    $0x400258,%edi
  40016b:	bd 8c 02 40 00       	mov    $0x40028c,%ebp
  400170:	bb 01 00 00 00       	mov    $0x1,%ebx
  400175:	e8 86 fe ff ff       	call   400000 <print>
  40017a:	bf 72 02 40 00       	mov    $0x400272,%edi
  40017f:	e8 7c fe ff ff       	call   400000 <print>
  400184:	45 31 c9             	xor    %r9d,%r9d
  400187:	49 ba db 34 b6 d7 82 	movabs $0x431bde82d7b634db,%r10
  40018e:	de 1b 43 
  400191:	66 66 2e 0f 1f 84 00 	data16 cs nopw 0x0(%rax,%rax,1)
  400198:	00 00 00 00 
  40019c:	66 66 2e 0f 1f 84 00 	data16 cs nopw 0x0(%rax,%rax,1)
  4001a3:	00 00 00 00 
  4001a7:	66 66 2e 0f 1f 84 00 	data16 cs nopw 0x0(%rax,%rax,1)
  4001ae:	00 00 00 00 
  4001b2:	66 66 2e 0f 1f 84 00 	data16 cs nopw 0x0(%rax,%rax,1)
  4001b9:	00 00 00 00 
  4001bd:	0f 1f 00             	nopl   (%rax)
  4001c0:	4c 89 c8             	mov    %r9,%rax
  4001c3:	4d 89 c8             	mov    %r9,%r8
  4001c6:	49 f7 e2             	mul    %r10
  4001c9:	48 c1 ea 12          	shr    $0x12,%rdx
  4001cd:	48 69 c2 40 42 0f 00 	imul   $0xf4240,%rdx,%rax
  4001d4:	49 29 c0             	sub    %rax,%r8
  4001d7:	74 37                	je     400210 <_start+0x1c0>
  4001d9:	c7 44 24 20 00 00 00 	movl   $0x0,0x20(%rsp)
  4001e0:	00 
  4001e1:	8b 44 24 20          	mov    0x20(%rsp),%eax
  4001e5:	49 83 c1 01          	add    $0x1,%r9
  4001e9:	3d e7 03 00 00       	cmp    $0x3e7,%eax
  4001ee:	7f d0                	jg     4001c0 <_start+0x170>
  4001f0:	8b 44 24 20          	mov    0x20(%rsp),%eax
  4001f4:	83 c0 01             	add    $0x1,%eax
  4001f7:	89 44 24 20          	mov    %eax,0x20(%rsp)
  4001fb:	8b 44 24 20          	mov    0x20(%rsp),%eax
  4001ff:	3d e7 03 00 00       	cmp    $0x3e7,%eax
  400204:	7e ea                	jle    4001f0 <_start+0x1a0>
  400206:	eb b8                	jmp    4001c0 <_start+0x170>
  400208:	0f 1f 84 00 00 00 00 	nopl   0x0(%rax,%rax,1)
  40020f:	00 
  400210:	49 83 c0 01          	add    $0x1,%r8
  400214:	41 80 b8 8c 02 40 00 	cmpb   $0x0,0x40028c(%r8)
  40021b:	00 
  40021c:	75 f2                	jne    400210 <_start+0x1c0>
  40021e:	48 89 d8             	mov    %rbx,%rax
  400221:	48 89 df             	mov    %rbx,%rdi
  400224:	48 89 ee             	mov    %rbp,%rsi
  400227:	4c 89 c2             	mov    %r8,%rdx
  40022a:	0f 05                	syscall
  40022c:	49 89 c0             	mov    %rax,%r8
  40022f:	eb a8                	jmp    4001d9 <_start+0x189>
  400231:	31 f6                	xor    %esi,%esi
  400233:	49 89 e1             	mov    %rsp,%r9
  400236:	e9 07 ff ff ff       	jmp    400142 <_start+0xf2>
