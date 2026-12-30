#pragma once

class CGameObject;
class CEntityAlive;

// Level-local shared observations; IDs are resolved before use, never retained pointers.
class CCrowSharedMemory
{
public:
    struct SPerch
    {
        Fvector Contact;
        Fvector Flesh;
        bool Valid = true;
    };
    struct SObservation
    {
        int X, Y, Z;
        float Radius;
        u32 Created, LastUse;
        xr_vector<ALife::_OBJECT_ID> Threats, Food;
    };
    static CCrowSharedMemory& Get();
    bool ReloadConfig();
    void Update();
    void RegisterBird(ALife::_OBJECT_ID Bird);
    void UnregisterBird(ALife::_OBJECT_ID Bird);
    void InvalidateObject(ALife::_OBJECT_ID Object);
    void ClaimFood(ALife::_OBJECT_ID Bird, ALife::_OBJECT_ID Corpse, const Fvector* Contact = nullptr);
    void RejectPerch(ALife::_OBJECT_ID Corpse, const Fvector& Contact);
    void ReleaseFood(ALife::_OBJECT_ID Bird);
    u32 FoodUsers(ALife::_OBJECT_ID Corpse) const;
    const SObservation* Observe(const Fvector& Point, float Radius);
    const xr_vector<SPerch>* CorpsePerches(CGameObject& Bird, ALife::_OBJECT_ID Corpse, float Gap, float GroundOffset);
    static bool FoodContact(CGameObject& Bird, CEntityAlive& Corpse, const Fvector& From, Fvector& Point);
    static bool BodyOutsideCorpse(CGameObject& Bird, CEntityAlive& Corpse, const Fvector& Root, float Radius);

private:
    struct SCellKey
    {
        int X, Y, Z;
        bool operator<(const SCellKey& Other) const
        {
            if (X != Other.X)
            {
                return X < Other.X;
            }
            if (Y != Other.Y)
            {
                return Y < Other.Y;
            }
            return Z < Other.Z;
        }
    };
    struct SConfig
    {
        // Zero disables only the optional count cap; idle expiration still frees entries.
        u32 MaxCachedCorpses = 0;
        u32 MaxCachedObservations = 0;
        u32 PerchCount = 0;
        u32 CorpseRefreshMs = 0;
        u32 ObservationRefreshMs = 250;
        u32 PerchAttempts = 32;
        u32 PerchRetryMs = 2000;
        u32 CorpseIdleMs = 15000;
        u32 ObservationIdleMs = 5000;
        u32 MaintenanceMs = 250;
        u32 PerchProbesPerFrame = 2;
        u32 ObservationQueriesPerFrame = 8;
        float CellSize = 16.f;
        float CorpseMoveDistance = .05f;
    };
    SConfig Config;
    bool ConfigLoaded = false;
    struct SFoodClaim
    {
        ALife::_OBJECT_ID Bird, Corpse;
        bool HasPerch = false;
        Fvector Contact;
    };
    struct SCorpse
    {
        ALife::_OBJECT_ID Id;
        Fvector Centre, Position, Forward, BoxMin, BoxMax;
        float Gap, GroundOffset;
        u32 Created, LastUse, Attempt = 0;
        u32 FailedAttempts = 0, RetryStarted = 0;
        xr_vector<SPerch> Perches;
    };
    void Maintain();
    xr_vector<ALife::_OBJECT_ID> Birds;
    xr_vector<SFoodClaim> Claims;
    xr_map<ALife::_OBJECT_ID, SCorpse> Corpses;
    xr_map<SCellKey, SObservation> Observations;
    u32 InvalidationFrame = u32(-1);
    xr_hash_set<ALife::_OBJECT_ID> InvalidatedObjects;
    u32 MaintenanceTime = 0, ProbeFrame = u32(-1), ProbesRemaining = 0;
    u32 ObservationFrame = u32(-1), ObservationsRemaining = 0;
};
