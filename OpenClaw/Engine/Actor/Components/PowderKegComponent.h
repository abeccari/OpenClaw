#ifndef __POWDER_KEG_COMPONENT_H__
#define __POWDER_KEG_COMPONENT_H__

#include "../../SharedDefines.h"
#include "../ActorComponent.h"

enum PowderKegState
{
    PowderKegState_Idle,
    PowderKegState_Carried,
    PowderKegState_Thrown
};

class AnimationComponent;
class HealthComponent;
class PositionComponent;

// Lets a powder keg be lifted, carried and thrown. A thrown keg explodes on impact.
//
// Methods which change the keg's physics body (Lift, Drop, Throw) must not be called
// from collision callbacks, because the physics world is locked at that time.
class PowderKegComponent : public ActorComponent
{
public:
    PowderKegComponent();
    virtual ~PowderKegComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;
    virtual TiXmlElement* VGenerateXml() override;

    // Closest keg which can be lifted by someone standing at given position, NULL if there is none
    static PowderKegComponent* FindLiftableKeg(const Point& position, Direction direction);
    // NULL if the keg does not exist anymore
    static PowderKegComponent* FindKeg(uint32 actorId);

    void Lift();
    void SetCarriedPosition(const Point& position);
    void Drop(const Point& position);
    void Throw(const Point& position, Direction direction);

    // Safe to call from collision callbacks
    void OnImpact();

    uint32 GetActorId() const;

private:
    bool CanBeLifted() const;
    void MoveTo(const Point& position);
    void Release(const Point& position, const Point& velocity);
    void AddImpactSensor(uint32 collisionMask);

    static std::vector<PowderKegComponent*> s_Kegs;

    PowderKegState m_State;
    bool m_bHitSomething;
    bool m_bHasDeathTileSensor;
    int m_ThrownTimeMs;

    shared_ptr<IGamePhysics> m_pPhysics;
    AnimationComponent* m_pAnimationComponent;
    HealthComponent* m_pHealthComponent;
    PositionComponent* m_pPositionComponent;
};

#endif
