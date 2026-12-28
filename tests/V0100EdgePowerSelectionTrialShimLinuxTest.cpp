#include <StarfieldDualSense/PowerSelectionTrial.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/mman.h>
extern "C" {
std::uint64_t resolverArgs[3]{}, getterArgs[6]{};
std::uint8_t getterXmm[96]{};
std::uint64_t selected=0x9999;
std::uint64_t invokeShim(void* shim);
std::uint64_t getter();
__attribute__((ms_abi,noinline)) std::uint64_t resolve(std::uint64_t player,std::uint64_t equipped,std::uint64_t event) {
    resolverArgs[0]=player;resolverArgs[1]=equipped;resolverArgs[2]=event;
    asm volatile("pxor %%xmm0,%%xmm0;pxor %%xmm1,%%xmm1;pxor %%xmm2,%%xmm2;pxor %%xmm3,%%xmm3;pxor %%xmm4,%%xmm4;pxor %%xmm5,%%xmm5":::"xmm0","xmm1","xmm2","xmm3","xmm4","xmm5");
    return selected;
}
}
asm(R"(
.text
.global invokeShim
invokeShim:
 push %rbx
 push %r12
 push %r13
 mov %rdi,%r13
 sub $0x30,%rsp
 mov $0x1111,%rcx
 mov $0x2202,%rdx
 mov $0x3333,%r8
 mov $0x4444,%r9
 mov $0x5555,%rsi
 mov $0x6666,%rbx
 movq $0x7777,0x20(%rsp)
 pcmpeqd %xmm0,%xmm0
 pcmpeqd %xmm1,%xmm1
 pcmpeqd %xmm2,%xmm2
 pcmpeqd %xmm3,%xmm3
 pcmpeqd %xmm4,%xmm4
 pcmpeqd %xmm5,%xmm5
 call *%r13
 add $0x30,%rsp
 pop %r13
 pop %r12
 pop %rbx
 ret
.global getter
getter:
 mov %rcx,getterArgs(%rip)
 mov %rdx,getterArgs+8(%rip)
 mov %r8,getterArgs+16(%rip)
 mov %r9,getterArgs+24(%rip)
 mov 0x28(%rsp),%rax
 mov %rax,getterArgs+32(%rip)
 mov %rsi,getterArgs+40(%rip)
 movdqu %xmm0,getterXmm(%rip)
 movdqu %xmm1,getterXmm+16(%rip)
 movdqu %xmm2,getterXmm+32(%rip)
 movdqu %xmm3,getterXmm+48(%rip)
 movdqu %xmm4,getterXmm+64(%rip)
 movdqu %xmm5,getterXmm+80(%rip)
 mov $0xABCD,%rax
 ret
)");
int main(){
 using namespace sds::powerTrial;
 auto b=makeShim(reinterpret_cast<std::uint64_t>(&resolve),reinterpret_cast<std::uint64_t>(&getter));
 auto* page=mmap(nullptr,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
 if(page==MAP_FAILED)return 1;
 std::memcpy(page,b.data(),b.size()); if(mprotect(page,4096,PROT_READ|PROT_EXEC))return 2;
 for(auto v:{0x9999ull,0ull,0x5555ull}){
  selected=v; auto ret=invokeShim(page);if(ret!=0xABCD)return 3;
  const std::uint64_t expectedR[]{0x1111,0x5555,0x6666},expectedG[]{0x1111,0x2202,0x3333,0x4444,0x7777,v};
  if(std::memcmp(resolverArgs,expectedR,sizeof(expectedR))||std::memcmp(getterArgs,expectedG,sizeof(expectedG)))return 4;
  for(auto q:getterXmm)if(q!=255)return 5;
 }
 munmap(page,4096);puts("PASS: Win64 ABI shim: original register/stack arguments and XMM lanes, resolver arguments, alternate/null/original RSI and getter return value");
}
