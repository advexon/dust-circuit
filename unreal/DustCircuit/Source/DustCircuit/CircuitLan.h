#pragma once

#include "CoreMinimal.h"

class FSocket;
class FInternetAddr;

struct FCircuitLobbyListing
{
    FString Endpoint;
    int32 Venue=0, Format=0, Humans=0, Port=0;
    double LastSeen=0;
};

// A waiting listen server periodically announces its actual game port on the local subnet.
// Searching is opt-in and belongs to the join dialog. Neither side needs an online account.
class FCircuitLan
{
public:
    ~FCircuitLan();
    void Update(bool Host,bool Browse,int32 Venue,int32 Format,int32 Humans,int32 Port);
    void Stop();
    const TArray<FCircuitLobbyListing>& Listings() const {return Rows;}
    int32 Revision=0;
    bool Listening() const {return Socket!=nullptr && Mode==2;}

private:
    FSocket* Socket=nullptr;
    TSharedPtr<FInternetAddr> Group;
    TArray<FCircuitLobbyListing> Rows;
    int32 Mode=0;
    double NextPoll=0;
    bool Open(bool Host);
};
