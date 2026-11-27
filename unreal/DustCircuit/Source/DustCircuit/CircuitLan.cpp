#include "CircuitLan.h"
#include "CircuitRoyale.h"
#include "IPAddress.h"
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "Misc/NetworkVersion.h"

namespace
{
constexpr int32 DiscoveryPort=36942;
constexpr uint8 Signature[]={0x44,0x43,0x4c,0x01};
constexpr int32 PacketSize=13;
}

FCircuitLan::~FCircuitLan(){Stop();}

void FCircuitLan::Stop()
{
    if(Socket) {
        Socket->Close();
        if(auto* S=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) S->DestroySocket(Socket);
        Socket=nullptr;
    }
    Group.Reset();
    Rows.Reset();
    NextPoll=0;
    Mode=0;
    ++Revision;
}

bool FCircuitLan::Open(bool Host)
{
    auto* S=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if(!S) return false;
    Group=S->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
    bool Valid=false;
    Group->SetIp(TEXT("239.255.41.93"),Valid);
    Group->SetPort(DiscoveryPort);
    Socket=S->CreateSocket(NAME_DGram,TEXT("Dust Circuit LAN lobbies"),FNetworkProtocolTypes::IPv4);
    if(!Socket || !Valid) return false;
    Socket->SetNonBlocking();
    if(Host) return Socket->SetMulticastTtl(1) && Socket->SetMulticastLoopback(true);
    const auto Any=S->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
    Any->SetAnyAddress();
    Any->SetPort(DiscoveryPort);
    return Socket->SetReuseAddr(true) && Socket->Bind(*Any) && Socket->JoinMulticastGroup(*Group);
}

void FCircuitLan::Update(bool Host,bool Browse,int32 Venue,int32 Format,int32 Humans,int32 Port)
{
    const int32 Want=Host?1:Browse?2:0;
    if(Mode!=Want){Stop();Mode=Want;}
    if(!Want) return;
    const double Now=FPlatformTime::Seconds();
    if(Now<NextPoll) return;
    if(!Socket && !Open(Host)) {
        Stop(); Mode=Want; NextPoll=Now+3.;
        return;
    }
    const uint32 Build=FNetworkVersion::GetLocalNetworkVersion();
    if(Host) {
        NextPoll=Now+.70;
        if(Port<1 || Port>65535 || Humans>=ACircuitRoyale::Entrants) return;
        const uint8 Packet[PacketSize]={Signature[0],Signature[1],Signature[2],Signature[3],
            uint8(Build>>24),uint8(Build>>16),uint8(Build>>8),uint8(Build),
            uint8(Port>>8),uint8(Port),uint8(Venue),uint8(Format),uint8(Humans)};
        int32 Sent=0;
        Socket->SendTo(Packet,PacketSize,Sent,*Group);
        return;
    }
    NextPoll=Now+.18;
    const auto Sender=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
    for(int Count=0;Count<32;++Count) {
        uint8 Data[256];int32 Size=0;
        if(!Socket->RecvFrom(Data,sizeof(Data),Size,*Sender)) break;
        if(Size!=PacketSize || FMemory::Memcmp(Data,Signature,sizeof(Signature))!=0) continue;
        const uint32 Version=(uint32(Data[4])<<24)|(uint32(Data[5])<<16)|(uint32(Data[6])<<8)|Data[7];
        const int32 GamePort=(int32(Data[8])<<8)|Data[9];
        if(Version!=Build || !GamePort || Data[10]>=ACircuitRoyale::VenueCount() ||
           Data[11]>2 || Data[12]<1 || Data[12]>=ACircuitRoyale::Entrants) continue;
        Sender->SetPort(GamePort);
        const FString Endpoint=Sender->ToString(true);
        auto* Row=Rows.FindByPredicate([&](const auto& L){return L.Endpoint==Endpoint;});
        if(!Row){
            if(Rows.Num()>=10) continue;
            Row=&Rows.AddDefaulted_GetRef();Row->Endpoint=Endpoint;
            ++Revision;
        }
        if(Row->Venue!=Data[10] || Row->Format!=Data[11] || Row->Humans!=Data[12]) ++Revision;
        Row->Venue=Data[10];Row->Format=Data[11];Row->Humans=Data[12];
        Row->Port=GamePort;Row->LastSeen=Now;
    }
    if(Rows.RemoveAll([&](const auto& L){return Now-L.LastSeen>3.;})) ++Revision;
}
