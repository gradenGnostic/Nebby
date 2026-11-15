#include "oot3d_native_pica_frontend.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <memory>
using namespace Oot3dNativeGame;
struct CountingSink final:Oot3dPicaPacketSink {
    uint64_t draws=0;
    bool SubmitHardwareRegisterWrite(const Oot3dPicaHardwareRegisterWrite&,std::string*) override {return true;}
    bool SubmitDrawPacket(const Oot3dPicaDrawPacket& p,std::string*) override {
        assert(p.Registers[0x228]==3);++draws;return true;
    }
};
int main() {
    CountingSink sink;
    auto frontend=std::make_unique<Oot3dNativePicaFrontend>(&sink);
    Oot3dGspCommandPacket command{};command.Control=1;
    command.Parameters[0]=0x14002000;command.Parameters[1]=16;
    const std::array<uint32_t,4> words={3,0x000f0228,1,0x000f022e};
    std::string error;
    assert(frontend->SubmitGspCommand(command,words,&error));
    assert(frontend->PendingDrawPackets().size()==1 && sink.draws==1);
    frontend->SetDiagnosticHistoryEnabled(false);
    for(unsigned i=0;i<100000;++i) {
        assert(frontend->SubmitGspCommand(command,words,&error));
        assert(frontend->PendingDrawPackets().empty());
        assert(frontend->PendingRegisterWrites().empty());
        assert(frontend->PendingGspCommands().empty());
    }
    assert(sink.draws==100001 && frontend->ReadPicaRegister(0x228)==3);
    std::puts("100001 packets delivered; no retained diagnostic packet/register/GSP history");
}
