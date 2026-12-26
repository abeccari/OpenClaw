#include "PowderKegComponent.h"

#include "AnimationComponent.h"
#include "PositionComponent.h"
#include "ControllerComponents/HealthComponent.h"
#include "../Actor.h"

#include "../../ActorDefinitions.h"
#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"
#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"

const char* PowderKegComponent::g_Name = "PowderKegComponent";

std::vector<PowderKegComponent*> PowderKegComponent::s_Kegs;

// How far from the carrier can the keg be to get lifted, in pixels
static const double LIFT_REACH_FRONT = 70.0;
static const double LIFT_REACH_BACK = 15.0;
static const double LIFT_REACH_VERTICAL = 60.0;

// Physics units (meters per second)
static const double THROW_SPEED_X = 7.5;
static const double THROW_SPEED_Y = -1.5;

// Safety net for kegs which never hit anything, e.g. when thrown out of the level
static const int MAX_THROWN_TIME_MS = 5000;

PowderKegComponent::PowderKegComponent()
    :
    m_State(PowderKegState_Idle),
    m_bHitSomething(false),
    m_bHasDeathTileSensor(false),
    m_ThrownTimeMs(0),
    m_pAnimationComponent(NULL),
    m_pHealthComponent(NULL),
    m_pPositionComponent(NULL)
{ }

PowderKegComponent::~PowderKegComponent()
{
    s_Kegs.erase(std::remove(s_Kegs.begin(), s_Kegs.end(), this), s_Kegs.end());
}

bool PowderKegComponent::VInit(TiXmlElement* pData)
{
    m_pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    return m_pPhysics != nullptr;
}

void PowderKegComponent::VPostInit()
{
    m_pAnimationComponent = m_pOwner->GetRawComponent<AnimationComponent>(true);
    m_pHealthComponent = m_pOwner->GetRawComponent<HealthComponent>(true);
    m_pPositionComponent = m_pOwner->GetPositionComponent().get();

    s_Kegs.push_back(this);
}

TiXmlElement* PowderKegComponent::VGenerateXml()
{
    return new TiXmlElement(VGetName());
}

void PowderKegComponent::VUpdate(uint32 msDiff)
{
    if (m_State != PowderKegState_Thrown || m_pHealthComponent->GetHealth() <= 0)
    {
        return;
    }

    m_ThrownTimeMs += msDiff;
    if (m_bHitSomething || m_ThrownTimeMs > MAX_THROWN_TIME_MS)
    {
        // Losing all health makes the keg explode, the same way as if it was shot
        m_pHealthComponent->AddHealth(
            -m_pHealthComponent->GetHealth(),
            DamageType_Explosion,
            m_pPositionComponent->GetPosition(),
            m_pOwner->GetGUID());
    }
}

PowderKegComponent* PowderKegComponent::FindLiftableKeg(const Point& position, Direction direction)
{
    PowderKegComponent* pClosestKeg = NULL;
    double closestDistance = 0.0;

    for (PowderKegComponent* pKeg : s_Kegs)
    {
        if (!pKeg->CanBeLifted())
        {
            continue;
        }

        const Point kegPosition = pKeg->m_pPositionComponent->GetPosition();
        double distanceX = kegPosition.x - position.x;
        if (direction == Direction_Left)
        {
            distanceX *= -1.0;
        }

        if (distanceX < -LIFT_REACH_BACK || distanceX > LIFT_REACH_FRONT ||
            fabs(kegPosition.y - position.y) > LIFT_REACH_VERTICAL)
        {
            continue;
        }

        if (pClosestKeg == NULL || fabs(distanceX) < closestDistance)
        {
            pClosestKeg = pKeg;
            closestDistance = fabs(distanceX);
        }
    }

    return pClosestKeg;
}

PowderKegComponent* PowderKegComponent::FindKeg(uint32 actorId)
{
    for (PowderKegComponent* pKeg : s_Kegs)
    {
        if (pKeg->GetActorId() == actorId)
        {
            return pKeg;
        }
    }

    return NULL;
}

uint32 PowderKegComponent::GetActorId() const
{
    return m_pOwner->GetGUID();
}

bool PowderKegComponent::CanBeLifted() const
{
    return m_State == PowderKegState_Idle && m_pHealthComponent->GetHealth() > 0;
}

void PowderKegComponent::Lift()
{
    if (!CanBeLifted())
    {
        return;
    }

    m_State = PowderKegState_Carried;
    m_pPhysics->VSetLinearSpeed(GetActorId(), Point(0, 0));
    m_pPhysics->VDeactivate(GetActorId());
    m_pAnimationComponent->SetAnimation("lifted2");
}

void PowderKegComponent::SetCarriedPosition(const Point& position)
{
    if (m_State == PowderKegState_Carried)
    {
        MoveTo(position);
    }
}

void PowderKegComponent::Drop(const Point& position)
{
    if (m_State != PowderKegState_Carried)
    {
        return;
    }

    m_State = PowderKegState_Idle;
    m_pAnimationComponent->SetAnimation("lifted");

    // Kegs normally ignore death tiles, so a dropped one would fall through them forever
    if (!m_bHasDeathTileSensor)
    {
        AddImpactSensor(CollisionFlag_Death);
        m_bHasDeathTileSensor = true;
    }

    Release(position, Point(0, 0));
}

void PowderKegComponent::Throw(const Point& position, Direction direction)
{
    if (m_State != PowderKegState_Carried)
    {
        return;
    }

    m_State = PowderKegState_Thrown;
    m_bHitSomething = false;
    m_ThrownTimeMs = 0;
    m_pAnimationComponent->SetAnimation("thrown");

    AddImpactSensor(CollisionFlag_DynamicActor | CollisionFlag_Crate | CollisionFlag_Death);

    Release(position, Point(direction == Direction_Left ? -THROW_SPEED_X : THROW_SPEED_X, THROW_SPEED_Y));
}

void PowderKegComponent::OnImpact()
{
    // Explosion has to wait for the next update, physics world is locked now
    if (m_State == PowderKegState_Thrown)
    {
        m_bHitSomething = true;
    }
}

void PowderKegComponent::MoveTo(const Point& position)
{
    m_pPhysics->VSetPosition(GetActorId(), position);
    m_pPositionComponent->SetPosition(position);

    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Move_Actor(GetActorId(), position)));
}

void PowderKegComponent::Release(const Point& position, const Point& velocity)
{
    MoveTo(position);
    m_pPhysics->VActivate(GetActorId());
    m_pPhysics->VSetLinearSpeed(GetActorId(), velocity);
}

void PowderKegComponent::AddImpactSensor(uint32 collisionMask)
{
    // Enemies and crates do not collide with kegs, but they do collide with bullets
    ActorFixtureDef sensorDef;
    sensorDef.fixtureType = FixtureType_PowderKeg;
    sensorDef.collisionShape = "Rectangle";
    sensorDef.isSensor = true;
    sensorDef.size = Point(40, 40);
    sensorDef.collisionFlag = CollisionFlag_Bullet;
    sensorDef.collisionMask = collisionMask;

    m_pPhysics->VAddActorFixtureToBody(GetActorId(), &sensorDef);
}
