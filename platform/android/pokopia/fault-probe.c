// Exercise the real stock-driver device's Linux ARM64 signal context.
#define _GNU_SOURCE
#include "android_fault.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>
static void *page;
static volatile sig_atomic_t caught;
static void handler(int sig,siginfo_t *info,void *context) {
    if(sig!=SIGSEGV || info->si_addr!=page || pokopia_android_fault_flags(context)!=2)_exit(2);
    caught++;
    if(mprotect(page,4096,PROT_READ|PROT_WRITE))_exit(3);
}
int main(void) {
    page=mmap(0,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(page==MAP_FAILED)return 1;
    struct sigaction action={.sa_sigaction=handler,.sa_flags=SA_SIGINFO};
    sigaction(SIGSEGV,&action,0);
    if(mprotect(page,4096,PROT_READ))return 1;
    *(volatile unsigned char *)page=123;
    printf("ARM64_WRITE_FAULT=%s faults=%d value=%u\n",caught==1?"PASS":"FAIL",caught,*(unsigned char *)page);
    return caught!=1;
}
