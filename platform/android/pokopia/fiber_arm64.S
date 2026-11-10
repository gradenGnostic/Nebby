// AAPCS64 fiber switch. x18 is Android's platform register and stays per thread.
.text
.p2align 4
.global plat_fiber_swap
.type plat_fiber_swap,%function
plat_fiber_swap:
 sub sp,sp,#192
 stp x19,x20,[sp,#0]
 stp x21,x22,[sp,#16]
 stp x23,x24,[sp,#32]
 stp x25,x26,[sp,#48]
 stp x27,x28,[sp,#64]
 stp x29,x30,[sp,#80]
 stp d8,d9,[sp,#96]
 stp d10,d11,[sp,#112]
 stp d12,d13,[sp,#128]
 stp d14,d15,[sp,#144]
 mrs x9,fpcr
 mrs x10,fpsr
 stp x9,x10,[sp,#160]
 mov x9,sp
 str x9,[x0]
 mov sp,x1
 ldp x19,x20,[sp,#0]
 ldp x21,x22,[sp,#16]
 ldp x23,x24,[sp,#32]
 ldp x25,x26,[sp,#48]
 ldp x27,x28,[sp,#64]
 ldp x29,x30,[sp,#80]
 ldp d8,d9,[sp,#96]
 ldp d10,d11,[sp,#112]
 ldp d12,d13,[sp,#128]
 ldp d14,d15,[sp,#144]
 ldp x9,x10,[sp,#160]
 msr fpcr,x9
 msr fpsr,x10
 add sp,sp,#192
 ret
.size plat_fiber_swap,.-plat_fiber_swap
.global plat_fiber_entry
.type plat_fiber_entry,%function
plat_fiber_entry:
 mov x0,x20
 blr x19
 brk #0
.size plat_fiber_entry,.-plat_fiber_entry
.section .note.GNU-stack,"",%progbits
