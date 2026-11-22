/* veh_turret.cpp -- CTurret, a mounted gun (SOCOM 1's veh_turret.cpp, by its static initialiser:
 * SOCOM II's 0x404240 builds the definitions (0x4A4038) and the turret list (0x4A4058) and sets
 * turret_debug_mask's bits, as SOCOM 1's __sinit_veh_turret.cpp does). OVL1 0x3A71A0-0x3ACA5F,
 * opening with the copies of its inline virtual overrides and closing with the two vectors'
 * destructors; CVehicle's unit follows. Defined in reverse of their image order (-inline
 * deferred). */

#include <algorithm>
#include <string.h>

#include "zveh.h"
/* the DI pool's request helpers -- RequestRay, its get and set-up and CNewDiDir -- are seal_dipool.h's
 * (the kit's round 51), shared with the SEALs' _GetTargetPerception: OVL1 0x3A7E30 / 0x3A7DD0 are this
 * unit's out-of-line copies */
#include "../zseal/seal_dipool.h"

using namespace zdb;

/* the network platform's state (fts_net_platform.cpp's class): only the send a gunner's turret
 * makes */
class CZPlatformState {
public:
    static void UpdateLocalPlatform(CTurret *turret, bool now);
};

/* not yet written here (placeholders): the turret list's remove and the turret's halves of the
 * tick */
extern "C" {
/* the yaw joint and the pitch joint turned by a rate over a step into a matrix, the angle reached
 * written out; whether the joint moved (not written: 0x3A76D0, 0x3A7490 -- the pitch's limited,
 * its third float 0x3C0). The floats come first: Rotate's set-up loads the rate ahead of the node
 * and moves the step to $f12 before the call (the pointers first, the floats last: 2 off) */
bool func_003A76D0(CTurret *t, float dT, float rate, CNode *node, CMatrix *m, float *angle);
bool func_003A7490(CTurret *t, float dT, float rate, float extra, CNode *node, CMatrix *m,
                   float *angle);
void func_003A78E0(CTurret *turret, float dT);
void func_003A82C0(CTurret *turret);
void func_003A84E0(CTurret *turret);
void func_003A88C0(CTurret *turret, float dT);
/* the turrets made, and the most there may be (-1: no limit) -- the unit's statics */
extern int data_004A4020;
extern int data_003E0800;
}

CZSealBody *ftsGetPlayer();

/* SOCOM 1's file-static turret_debug_mask (0x4A4068: seven 1-bit flags, SOCOM II's 1, 0, 1, 1, 0,
 * 0, 0 where SOCOM 1's were 0, 0, 1, 1, 0, 0, 0; the class and the bits' names ours). Set in the
 * mem-initializer list, each is a word read-mask-write, `true` folded and `false` left `(0 & 1) << n`,
 * as both builds' initialisers have it */
class CTurretDebugMask {
public:
    CTurretDebugMask() : m_0(true), m_1(false), m_2(true), m_3(true), m_4(false), m_5(false), m_6(false) {}

    unsigned int m_0 : 1;
    unsigned int m_1 : 1;
    unsigned int m_2 : 1;
    unsigned int m_3 : 1;
    unsigned int m_4 : 1;
    unsigned int m_5 : 1;
    unsigned int m_6 : 1;
};

/* the initialiser (__sinit_veh_turret.cpp, 0x404240) builds these in order: the definitions and the
 * turret list (each vector's words zeroed in place, its destructor registered), then the switches */
CTurretDefVector CTurret::m_turret_def;
CTurretList CTurret::m_turrets;
static CTurretDebugMask turret_debug_mask;

/* the limits' defaults, in degrees (the unit's statics, 60 and 30; not named) */
extern "C" float data_003E0808;
extern "C" float data_003E0810;

/* a definition's defaults: no weapon or ammo, the strings empty, the trigger 1-2 up and 2-4 down,
 * the AI looking down -z, yaw within 60 degrees and pitch within 30, the rates 1, flag 2 set and
 * the AI's accuracy, range and discipline the turret's (SOCOM 1's constructor, the members SOCOM
 * II's; out of line, as SOCOM 1's: right after Parse in the image, ahead of the template tail) */
CTurretDef::CTurretDef() : m_weapon(EQUIP_NONE), m_ammo(AMMO_NONE), m_flags(0)
{
    m_name[0] = 0;
    m_20[0] = 0;
    m_destroyAnim[0] = 0;
    m_effect[0] = 0;
    m_parts[0][0] = 0;
    m_parts[1][0] = 0;
    m_parts[2][0] = 0;
    m_health = 0.0f;
    m_effectValue = 0.0f;
    m_team = 0;
    m_trigger.SetTimes(Rfloat(2.0f, 4.0f), Rfloat(1.0f, 2.0f));
    m_lookDir = CPnt3D::unit_nz;
    m_yaw.m_min = 0.017453292f * -data_003E0808;
    m_yaw.m_max = 0.017453292f * data_003E0808;
    m_pitch.m_min = 0.017453292f * -data_003E0810;
    m_pitch.m_max = 0.017453292f * data_003E0810;
    m_yawRate = 1.0f;
    m_pitchRate = 1.0f;
    SetFlag(2, true);
    m_aiParams.accuracy = 0.8f;
    m_aiParams.visual_range = 1000.0f;
    m_aiParams.target_discipline = 0.996195f;
    m_thermal = false;
    m_compass = false;
}

unsigned int ParseTeams(_zrdr *rdr);

/* a string field set, cut to its 31 characters, or emptied (veh_vehicle.cpp's twin: the length is
 * taken and not used; the name ours) */
static inline void SetDefString(char *dst, const char *src)
{
    if (!src) {
        dst[0] = 0;
    } else {
        (void)strlen(src);
        strncpy(dst, src, 31);
        dst[31] = 0;
    }
}

/* an angle's sine and cosine (ours, inline: the angle held in $f20 across the two calls) */
static inline void SinCos(float a, float *s, float *c)
{
    *s = sinf(a);
    *c = cosf(a);
}

/* a definition read: its name, up to three PARTS, the LIMITS (degrees in, radians kept) and RATES,
 * the EFFECT, the teams, the TRIGGER, the AI's look direction, the MANUAL and AUTOSCAN flags, the
 * compass, the mounting range and angle, the AI's parameters, the health, the WEAPON's name and
 * ammunition, the destruction anim; then the limits' sines and cosines, the largest limit held in
 * range (the AI's field of view, and its half's tangent), and the thermal flag (SOCOM 1's, with
 * SOCOM II's fields; the largest limit through the AI's _max -- its float instance is this unit's
 * tail copy, 0x3AB970) */
void CTurretDef::Parse(const char *name, _zrdr *rdr)
{
    SetDefString(m_name, name);

    float f = 0.0f;
    _zrdr *t;

    if ((t = zrdr_findtag(rdr, "PARTS")) != 0) {
        unsigned int n = t->Count();

        for (unsigned int i = 0; i < n && i < 3; i++) {
            _zrdr *item = t->Item(i);

            if (item)
                SetDefString(m_parts[i], item->String());
        }
    }
    if ((t = zrdr_findtag(rdr, "LIMITS")) != 0) {
        if (zrdr_findreal(t, "YAW", &m_yaw.m_min, 2)) {
            m_yaw.m_min *= 0.017453292f;
            m_yaw.m_max *= 0.017453292f;
        }
        if (zrdr_findreal(t, "PITCH", &m_pitch.m_min, 2)) {
            m_pitch.m_min *= 0.017453292f;
            m_pitch.m_max *= 0.017453292f;
        }
    }
    if ((t = zrdr_findtag(rdr, "RATES")) != 0) {
        zrdr_findreal(t, "YAW", &m_yawRate, 1);
        zrdr_findreal(t, "PITCH", &m_pitchRate, 1);
    }
    if ((t = zrdr_findtag(rdr, "EFFECT")) != 0) {
        _zrdr *item = t->Item(0);

        if (item)
            SetDefString(m_effect, item->String());
        item = t->Item(1);
        if (item)
            m_effectValue = item->Real();
    }
    if ((t = zrdr_findtag(rdr, "TEAM")) != 0 && t->type == ZRDR_ARRAY)
        m_team = ParseTeams(t);
    if ((t = zrdr_findtag(rdr, "TRIGGER")) != 0) {
        Rfloat dn;
        Rfloat up;

        zrdr_findRfloat(t, "dn_time", &dn);
        zrdr_findRfloat(t, "up_time", &up);
        m_trigger.SetTimes(dn, up);
    }
    zrdr_findPNT3D(rdr, "AI_LOOKDIR", (PNT3D *)&m_lookDir);
    if (zrdr_findtag(rdr, "MANUAL"))
        SetFlag(2, false);
    if (zrdr_findtag(rdr, "AUTOSCAN"))
        SetFlag(0x10, true);
    if (zrdr_findtag(rdr, "COMPASS"))
        m_compass = true;
    if (!zrdr_findreal(rdr, "MOUNTABLE_RANGE", &f, 1))
        f = 22.0f;
    f *= f;
    m_mountRange = f;
    if (!zrdr_findreal(rdr, "MOUNTABLE_ANGLE", &f, 1))
        f = 45.0f;
    f = cosf(0.017453292f * f);
    m_mountAngle = f;
    m_aiParams.Params()->Parse(zrdr_findtag(rdr, "ai_params"));
    if (zrdr_findreal(rdr, "HEALTH", &f, 1))
        m_health = f;
    if ((t = zrdr_findtag(rdr, "WEAPON")) != 0) {
        _zrdr *w;

        if ((w = zrdr_findtag(t, "NAME")) != 0) {
            _zrdr *item = w->Item(0);

            if (item)
                m_weapon = CZWeapon::GetWeaponId(item->String());
        }
        if ((w = zrdr_findtag(t, "AMMO")) != 0) {
            _zrdr *item = w->Item(0);

            if (item)
                m_ammo = CZAmmo::GetAmmoId(item->String());
        }
    }
    if ((t = zrdr_findtag(rdr, "DESTROY_ANIM")) != 0) {
        _zrdr *item = t->Item(0);

        if (item)
            SetDefString(m_destroyAnim, item->String());
    }
    SinCos(m_yaw.m_min, &m_yawTrig.m_sinmin, &m_yawTrig.m_cosmin);
    SinCos(m_yaw.m_max, &m_yawTrig.m_sinmax, &m_yawTrig.m_cosmax);
    SinCos(m_pitch.m_min, &m_pitchTrig.m_sinmin, &m_pitchTrig.m_cosmin);
    SinCos(m_pitch.m_max, &m_pitchTrig.m_sinmax, &m_pitchTrig.m_cosmax);

    float yaw = ai::_max(fabsf(m_yaw.m_min), fabsf(m_yaw.m_max));
    float pitch = ai::_max(fabsf(m_pitch.m_min), fabsf(m_pitch.m_max));

    SetMaxAngle(ai::_max(yaw, pitch));
    if (zrdr_findtag(rdr, "THERMAL"))
        m_thermal = true;
}

/* the definition whose name starts the node's (SOCOM 1's; called, never inlined) */
#pragma auto_inline off
const CTurretDef *CTurretDefVector::PrefixMatch(const char *name)
{
    if (name) {
        unsigned int i;
        unsigned int n = size();

        if (strlen(name)) {
            for (i = 0; i < n; i++) {
                CTurretDef *def = &(*this)[i];
                unsigned int len = def ? strlen(def->m_name) : 0;

                if (def && len && !strncmp(name, def->m_name, len))
                    return def;
            }
        }
    }
    return 0;
}
#pragma auto_inline reset

/* the definitions read: the vector sized to the "TURRET" list's pairs, each parsed from its name
 * and value. The count goes into a local ahead of the counter's zero, which then fills the resize
 * call's delay slot as the target's does (computed in the call's argument, MW put the this-move
 * there and sank the zero to the loop's first test). The resize is include/vector's over
 * CTurretDef's constructor: the unit's template tail (0x3AB5F0-0x3AC6DF) */
int CTurretDefVector::Init(const char *name, const char *path)
{
    _zrdr *rdr = zrdr_read(name, path, 0);

    if (rdr) {
        _zrdr *list = zrdr_findtag(rdr, "TURRET");
        unsigned int i;

        unsigned int n = (list ? list->Count() : 0) / 2;

        i = 0;
        resize(n);
        for (iterator it = begin(); it != end(); ++it, i += 2)
            (*it).Parse(list->Item(i)->String(), list->Item(i + 1));
    }
    zrdr_free((CRdrFile *)rdr);
    return size();
}

int CTurret::Init(const char *name, const char *path)
{
    return m_turret_def.Init(name, path);
}

void CTurret::ResetAmmo()
{
    for (CTurretList::iterator it = m_turrets.begin(); it != m_turrets.end(); ++it) {
        CTurret *t = *it;
        CZWeapon *w = t->m_weapon;

        t->m_ammo = w ? w->GetAmmoCapacity() * w->GetNumMags() : 0;
        t->m_3c0 = 0;
    }
}

void CTurret::LoadTurrets()
{
    CWorld *world = CWorld::m_world;
    CNodeVector &landmarks = world->m_landmarks;

    for (CNodeVector::iterator it = landmarks.begin(); it != landmarks.end(); ++it)
        ScanForTurretDefinitionHookups(*it, true);
    ScanForTurretDefinitionHookups(world, true);
}

/* SOCOM 1's constructor: an entity of type 3, the fire timer, the trigger, the target and the AI's
 * parameters built, the matrices made identity (twice: their constructors, then the body), the
 * definition's settings taken through Init, the node's ancestor under the world found, the turret
 * switched on and -- unless manual -- aimed once and placed on the AI map; listed last */
CTurret::CTurret(CNode *node, const CTurretDef &def)
    : CEntity((CEntity::TYPE)3, node), m_fireTimer(0.0f), m_240(0), m_254(1.0f), m_258(1.0f),
      m_25c(0.0f), m_260(1.0f), m_def(&def), m_ammoType(0), m_ammo(0), m_weapon(0), m_shots(0),
      m_380(CPnt3D::zero), m_38c(CPnt3D::unit_nz), m_398(CPnt3D::unit_nz), m_flags(0)
{
    m_yawNode = 0;
    m_pitchNode = 0;
    m_288 = 0;
    m_root = 0;
    SetHealth(1.0f);
    m_3c0 = 0.0f;
    m_2c0.SetIdentity();
    m_300.SetIdentity();
    m_340.SetIdentity();
    SetFlag(0x40, false);
    Init(node, def);

    CNode *p = node ? node->GetParent() : 0;

    if (p) {
        do {
            if (p == CWorld::m_world)
                break;
            node = p;
            p = p->GetParent();
        } while (p);
    }
    m_root = node;
    SetFlag(1, true);
    SetFlag(0x20, true);
    if (!GetFlag(2) && m_yawNode && m_pitchNode) {
        SampleDynamics(0.0f);
        Rotate(0.0f);
        UpdatePosW();

        unsigned int loc;

        if (AiMaps.GetLocation(&m_posW, *(CAiMapLoc *)&loc))
            *(unsigned int *)&m_mapLoc = loc;
    }
    m_turrets.push_back(this);
}

CTurret::~CTurret()
{
    m_turrets.Remove(this);
    if (m_turrets.size() == 0)
        FreeVector<std::vector<CTurret *> >(m_turrets);
}

/* a turret for the node, made and listed as an entity, unless the limit is reached */
static inline CTurret *NewTurret(CNode *node, const CTurretDef *def)
{
    CTurret *t = 0;

    if (!node)
        return 0;
    if (data_003E0800 > -1 && data_004A4020 >= data_003E0800)
        return 0;
    data_004A4020++;
    t = new CTurret(node, *def);
    CEntity::CreateEntity(t, true);
    t->UpdateAiMapLoc();
    return t;
}

CTurret *CTurret::Create(int index)
{
    CTurret *t = 0;
    CNode *node = NodeUniverse->GetElement(index);

    if (node) {
        const CTurretDef *def = m_turret_def.PrefixMatch(node->m_name);

        if (def)
            t = NewTurret(node, def);
    }
    return t;
}

/* shown whole or hidden: SetOpacity inlined (0x3AA020). The opacity is a local: passed straight,
 * MW substitutes the ternary for the inlined parameter at each of the six stores (0xF8 bytes) */
void CTurret::SetVisible(bool visible)
{
    float opacity = visible ? 1.0f : 0.0f;

    SetOpacity(opacity);
}

void CTurret::SetOpacity(float opacity)
{
    if (m_thermalScope)
        m_thermalScope->m_Opacity = opacity;
    if (m_scope)
        m_scope->m_Opacity = opacity;
    if (m_yawNode)
        m_yawNode->m_Opacity = opacity;
    if (m_pitchNode)
        m_pitchNode->m_Opacity = opacity;
    if (m_288)
        m_288->m_Opacity = opacity;
    if (m_root)
        m_root->m_Opacity = opacity;
}

void CTurret::SetThermal(CNode *node, bool thermal)
{
    CNode *scope = m_scope;
    CNode *thermalScope = m_thermalScope;

    if (node) {
        if (!scope) {
            scope = node->FindChild("scope", true);
            m_scope = scope;
        }
        if (!thermalScope) {
            thermalScope = node->FindChild("thermal_scope", true);
            m_thermalScope = thermalScope;
        }
    }
    thermal = thermalScope && m_thermal ? m_thermal : thermal;
    if (thermalScope)
        thermalScope->SetActive(thermal);
    if (scope)
        scope->SetActive(!thermal);
}

/* SOCOM 1's Init: the joints and the fire point found by the definition's part names (the pitch
 * joint fires when the third is missing and AUTOSCAN is set), the scopes found afresh, the health,
 * the trigger and the AI's parameters copied, the weapon and its ammunition looked up, the team
 * joined, the aim's direction and the joints' angles read off the nodes */
void CTurret::Init(CNode *node, const CTurretDef &def)
{
    if (!node)
        return;
    m_flags = def.m_flags.m_bits;
    m_yawNode = node->FindChild(def.m_parts[0], true);
    m_pitchNode = node->FindChild(def.m_parts[1], true);
    m_288 = node->FindChild(def.m_parts[2], true);
    if (!m_288 && GetFlag(0x10))
        m_288 = m_pitchNode;
    m_thermal = def.m_thermal;
    SetFlag(0x40, def.m_compass);
    m_thermalScope = 0;
    m_scope = 0;
    SetThermal(node, m_thermal);
    SetHealth(def.m_health);
    m_trigger = def.m_trigger;
    m_aiParams = def.m_aiParams;
    m_max_target_range_sq = m_aiParams.visual_range * m_aiParams.visual_range;
    m_weapon = &CZWeapon::m_listWeapons ? CZWeapon::m_listWeapons.GetWeapon(def.m_weapon) : 0;
    m_ammoType = &CZAmmo::m_ammolist ? CZAmmo::m_ammolist.GetAmmo(def.m_ammo) : 0;
    if (CZWeapon *w = m_weapon) {
        m_ammo = w->GetAmmoCapacity() * w->GetNumMags();
        if (!m_ammoType)
            m_ammoType = m_weapon->GetDefaultAmmo();
        m_fireTimer.m_min = m_weapon->m_firewait;
        m_fireTimer.m_range = 0.0f;
        if (m_fireTimer.m_timer != CAiTimer::infinite)
            m_fireTimer.m_timer = 0.0f;
    }
    SetTeamMask(def.m_team);
    JoinTeam(27);
    m_300.Transform(&CPnt3D::unit_nz, &m_38c, 1);
    m_398 = m_38c;
    if (m_yawNode)
        m_3b0 = atan2f(m_yawNode->m_matrix.m_matrix[2][0], m_yawNode->m_matrix.m_matrix[2][2]);
    if (m_pitchNode)
        m_3b8 = m_pitchNode->m_matrix.m_matrix[1][2];
}

void CTurret::OnMissionStart()
{
    if (GetFlag(2)) {
        m_240 = 0;
        if (GetFlag(0x40))
            CreateCompassAnchor(11, "Turret");
    }
}

void CTurret::UpdateCompassAnchor()
{
    if (m_anchor && !m_anchor->m_locked) {
        m_anchor->m_posW = m_posW;
        m_anchor->SetEnabled(IsOperational());
    }
}

void CTurret::SetActive(bool on)
{
    SetFlag(0x20, on);
    m_isAlive = on;
}

int CTurret::ScanForTurretDefinitionHookups(CNode *node, bool recurse)
{
    int n = 0;

    if (!node || m_turret_def.size() == 0)
        return 0;
    if (node->GetType() == 10)
        return 0;
    if (!node->m_name)
        return 0;
    const CTurretDef *def = m_turret_def.PrefixMatch(node->m_name);

    if (def) {
        NewTurret(node, def);
        n++;
    } else if (recurse) {
        CNodeVector &children = node->GetChildren();

        for (CNodeVector::iterator it = children.begin(); it != children.end(); ++it)
            n += ScanForTurretDefinitionHookups(*it, recurse);
    }
    return n;
}

void CTurret::UpdateAiMapLoc()
{
    unsigned int loc;

    if (AiMaps.GetLocation(&m_posW, *(CAiMapLoc *)&loc)) {
        *(unsigned int *)&m_mapLoc = loc;
        *(unsigned int *)&m_mapLocValid = loc;
    }
}

void CTurret::PreTick(float dT)
{
    CNode *root = m_root;

    if (root)
        SetFlag(1, GetFlag(0x20) && root->m_active);
    else
        SetFlag(1, false);
    if (GetFlag(1) && !GetFlag(2) && IsControlled() == false)
        SetFlag(1, false);
    if (GetFlag(1)) {
        SampleDynamics(dT);
        float r = m_aiParams.visual_range;

        m_254 = r;
        m_260 = 1.0f / r;
        m_258 = r * m_def->m_tanHalfAngle;
        m_25c = 25.0f;
        m_264 = m_posW;
        m_270 = m_38c;
        if (GetFlag(2))
            func_003A88C0(this, dT);
    }
}

/* the countdown run down, true once it has (an infinite one never runs) */
static inline bool Expired(const CAiTimer &t)
{
    return t.m_timer != CAiTimer::infinite && t.m_timer <= 0.0f;
}

static inline bool TickTimer(CAiTimer &t, float dT)
{
    bool r = false;

    if (t.m_timer != CAiTimer::infinite) {
        t.m_timer -= dT;
        r = Expired(t);
    }
    return r;
}

/* the countdown started over from a random period: the random factor in a local of its own, as
 * aitimer.h's CAiTimer::Period (and SOCOM 1's Fire) -- the target computes the range's product
 * into $f0 and pads the store's join with two nops; written inline in the sum it does neither */
static inline float RandomPeriod(const CAiTimer &t)
{
    float f;

    if (t.m_range == 0.0f)
        f = t.m_min;
    else {
        float r = 4.656612873e-10f * (float)rand();

        f = t.m_min + t.m_range * r;
    }
    return f;
}

static inline void ResetTimer(CAiTimer &t)
{
    t.m_timer = RandomPeriod(t);
}

/* the network test is the player in a local, assigned in the test (`pl = ftsGetPlayer(), m_control
 * != pl->m_control`: the player's controller loaded into v0 after the call, this one's into v1,
 * `beq v1,v0`) -- PrePostTick's player local, the comma keeping the call ahead of this one's load
 * (`m_control != ftsGetPlayer()->m_control` hoists that load above the call into a saved register,
 * the call's side first swaps the two registers); the timer's reset is aitimer.h's Period shape */
void CTurret::Tick(float dT)
{
    CZSealBody *pl;

    if (!GetFlag(1))
        return;
    if (GetFlag(2))
        func_003A84E0(this);
    else if (theNetwork.m_9 && (pl = ftsGetPlayer(), m_control != pl->m_control))
        func_003A78E0(this, dT);
    else if (m_control) {
        CEntityCtrl *ctrl = m_control;

        m_3a8 = m_def->m_yawRate * ctrl->m_throttle[2];
        m_3ac = m_def->m_pitchRate * ctrl->m_throttle[3];
        m_velR.x = m_3ac;
        m_velR.y = m_3a8;
        m_velR.z = 0.0f;
    }
    Rotate(dT);
    if (GetFlag(4)) {
        if (TickTimer(m_fireTimer, dT))
            Fire();
    } else
        ResetTimer(m_fireTimer);
}

void CTurret::PrePostTick(float dT)
{
    if (!GetFlag(1)) {
        UpdateCompassAnchor();
        return;
    }
    if (GetFlag(2)) {
        func_003A82C0(this);
        UpdateCompassAnchor();
        return;
    }
    if (theNetwork.m_9) {
        CZSealBody *player = ftsGetPlayer();

        if (m_control == player->m_control)
            CZPlatformState::UpdateLocalPlatform(this, false);
    }
}

void CTurret::UpdatePosW()
{
    m_posW = *(CPnt3D *)m_300.m_matrix[3];
}

void CTurret::ComputeNextPosition(float dT)
{
}

/* two points' dot product over x and z (ours: the mount test's facing and side compares) */
static inline float DotXZ(const CPnt3D &a, const CPnt3D &b)
{
    return a.x * b.x + a.z * b.z;
}

/* the mount test's backward cone, degrees (0x3E0830, initialised data; not named) and the height
 * difference allowed, squared (0x3E0828) */
extern "C" float data_003E0830;
extern "C" float data_003E0828;

/* may the SEAL mount it (CEntity's slot +0x5C, SOCOM II's; the SEAL asks the entity its controller
 * holds, with that entity again when it is a turret): not while flagged (bit 1) or controlled; with
 * a turret, the SEAL within the definition's mount range of it, close in height, facing within the
 * definition's mount angle of the turret's forward (over x and z) and standing behind it -- its offset
 * within a fixed cone of the turret's backward direction, the cone's cosine kept in a static */
bool CTurret::Virtual5C(CZSealBody *seal, CTurret *turret)
{
    bool ok = true;

    if (m_flags & 2)
        ok = false;
    if (ok && IsControlled() != false)
        ok = false;
    if (ok && turret) {
        CPnt3D sp = ((CEntity *)seal)->m_posW;
        CPnt3D d = turret->m_posW - sp;

        if (Dot(d, d) > m_def->m_mountRange)
            ok = false;
        if (d.y * d.y > data_003E0828)
            ok = false;
        if (ok) {
            CPnt3D a = *(CPnt3D *)((CEntity *)seal)->m_node->m_matrix.m_matrix[2];

            a.y = 0.0f;
            a.Normalize();
            CPnt3D b = *(CPnt3D *)turret->m_node->m_matrix.m_matrix[2];

            b.y = 0.0f;
            b.Normalize();
            if (DotXZ(a, b) < m_def->m_mountAngle)
                ok = false;
            static float limit = cosf(0.017453292f * data_003E0830);

            d.y = 0.0f;
            d.Normalize();
            if (DotXZ(d, b) > -limit)
                ok = false;
        }
    }
    return ok;
}

/* the turret's frame sampled: its matrix from the yaw node's parent and the inverse, the fire
 * point's position (the origin without its node) and the velocity as the step over the frame
 * (SOCOM 1's) */
void CTurret::SampleDynamics(float dT)
{
    if (m_yawNode && m_288) {
        sceVu0UnitMatrix(m_300.m_matrix);
        m_yawNode->m_parent->BuildMTW(m_300);
        sceVu0UnitMatrix(m_340.m_matrix);
        Vu0MatrixInverseWithUniformScale(&m_340, &m_300);

        CMatrix m;

        sceVu0UnitMatrix(m.m_matrix);

        CPnt3D old = m_380;

        if (m_288) {
            m_288->BuildMTW(m);
            m_380 = *(CPnt3D *)m.m_matrix[3];
        } else {
            m_380 = CPnt3D::zero;
        }

        CPnt3D d = m_380 - old;
        CPnt3D v = d * (1.0f / dT);

        m_velW = v;
    }
}

/* the yaw joint turned by its rate over the step: the node's x axis's (x, z) turned by the step's
 * angle; inside the definition's yaw limits (both 2D crosses with the limits' (sin, cos) of the
 * right sign) or clamped to the limit it passed, the joint's matrix rebuilt about y from the
 * normalised direction and its angle written out; whether it moved (0x3A76D0) */
extern "C" bool func_003A76D0(CTurret *t, float dT, float rate, CNode *node, CMatrix *m, float *angle)
{
    static CMatrix unit;
    float a = rate * dT;
    float s = sinf(a);
    float c = cosf(a);
    CPnt3D d;
    float x0 = node->m_matrix.m_matrix[0][0];
    float z0 = node->m_matrix.m_matrix[2][0];

    d.x = s * x0 + c * z0;
    d.y = 0.0f;
    d.z = c * x0 - s * z0;
    d.Normalize();

    const TURRET_LIMIT_TRIG &lim = t->m_def->m_yawTrig;
    float x = -d.x;
    float z = -d.z;
    float cmin = z * -lim.m_sinmin - x * -lim.m_cosmin;
    float cmax = z * -lim.m_sinmax - x * -lim.m_cosmax;
    bool moved = cmin <= 0.0f && cmax >= 0.0f;

    if (!moved) {
        if (cmin > 0.0f) {
            d.x = lim.m_sinmin;
            moved = true;
            d.z = t->m_def->m_yawTrig.m_cosmin;
        } else if (cmax < 0.0f) {
            d.x = lim.m_sinmax;
            moved = true;
            d.z = t->m_def->m_yawTrig.m_cosmax;
        }
    }
    if (moved) {
        d.Normalize();
        sceVu0CopyMatrix(m->m_matrix, node->m_matrix.m_matrix);
        m->m_matrix[0][0] = d.z;
        m->m_matrix[0][2] = -d.x;
        m->m_matrix[2][0] = d.x;
        m->m_matrix[2][2] = d.z;
        *angle = atan2f(d.x, d.z);
    }
    return moved;
}

/* the pitch joint turned by its rate over the step from the angle kept (0x3B8): its direction's
 * (sin, cos), inside the definition's pitch limits or clamped to the one it passed; then the angle
 * written out (asin of the direction's x) and, with an extra angle to add, the direction turned by
 * it; the joint's matrix rebuilt about x; whether it moved (0x3A7490) */
extern "C" bool func_003A7490(CTurret *t, float dT, float rate, float extra, CNode *node, CMatrix *m,
                              float *angle)
{
    static CMatrix unit;
    float a = rate * dT;
    float c = cosf(t->m_3b8 + a);
    float s = sinf(t->m_3b8 + a);
    CPnt3D d;

    d.x = s;
    d.y = 0.0f;
    d.z = c;
    d.Normalize();

    const TURRET_LIMIT_TRIG &lim = t->m_def->m_pitchTrig;
    float z = -d.z;
    float cmin = d.x * -lim.m_cosmin - z * lim.m_sinmin;
    float cmax = d.x * -lim.m_cosmax - z * lim.m_sinmax;
    bool moved = cmin <= 0.0f && cmax >= 0.0f;

    if (!moved) {
        if (cmin > 0.0f) {
            d.x = lim.m_sinmin;
            moved = true;
            d.z = t->m_def->m_pitchTrig.m_cosmin;
        } else if (cmax < 0.0f) {
            d.x = lim.m_sinmax;
            moved = true;
            d.z = t->m_def->m_pitchTrig.m_cosmax;
        }
    }
    if (moved) {
        *angle = asinf(d.x);
        if (fabsf(extra) > 0.001f) {
            c = cosf(*angle + extra);
            s = sinf(*angle + extra);
            d.x = s;
            d.z = c;
        }
        d.Normalize();
        sceVu0CopyMatrix(m->m_matrix, node->m_matrix.m_matrix);
        m->m_matrix[1][1] = d.z;
        m->m_matrix[1][2] = d.x;
        m->m_matrix[2][1] = -d.x;
        m->m_matrix[2][2] = d.z;
    }
    return moved;
}

/* the joints turned: the yaw's angle kept in 0x3B0, the pitch's in 0x3B8 (its extra cleared), then
 * the aim -- the pitch joint's world Z negated -- and bit 3 set, and while bit 1 is clear the scope's
 * frame from the pitch joint (SOCOM 1's Rotate, split; the name ours) */
void CTurret::Rotate(float dT)
{
    CMatrix m;
    float yaw;
    float pitch;

    if (func_003A76D0(this, dT, m_3a8, m_yawNode, &m, &yaw)) {
        m_yawNode->SetMatrix(&m);
        m_3b0 = yaw;
    }
    if (func_003A7490(this, dT, m_3ac, m_3c0, m_pitchNode, &m, &pitch)) {
        m_pitchNode->SetMatrix(&m);
        m_3b8 = pitch;
        m_3c0 = 0.0f;
    }
    sceVu0UnitMatrix(m.m_matrix);
    if (m_pitchNode->BuildMTW(m)) {
        CPnt3D *z = (CPnt3D *)m.m_matrix[2];

        m_38c.x = -z->x;
        m_38c.y = -z->y;
        m_38c.z = -z->z;
        m_flags |= 8;
    } else
        m_flags |= 8;
    if (!GetFlag(2)) {
        sceVu0UnitMatrix(m_2c0.m_matrix);
        m_pitchNode->BuildMTW(m_2c0);
    }
}

/* the pitch kicked and the turret turned at once, no time passing (0x3A7330: CZSealBody::Recoil's,
 * the recoil's angle; the name unknown). Written for the port, M3: its draft stored the kick at MW's
 * 0x3C0 -- CTurret is a CEntity, 0xC smaller on the host */
extern "C" void func_003A7330(CTurret *turret, float kick)
{
    turret->m_3c0 = kick;
    turret->Rotate(0.0f);
}

/* the AI's target (ai_target.cpp's class, OVL2): its sighting clock, the aim's spread and its
 * tick (0x60A460: kept current, dropped once it no longer counts) */
class CAiTarget {
public:
    void Tick(CEntity *self, float dT);
    float GetTimeSinceLastSighting() const;
    void ModifyAimDir(CPnt3D *dir, float error, float limit);
    void SetTarget(CTarget *target);   /* OVL2 0x60A5F0 */
};

/* an animation (zanim.h's CZAnim: only its activation with arguments) */
class CZAnim {
public:
    CZAnim *ActivateArg(int type, ...);
};

/* the entity a controller drives, none without one (inline; the name ours) */
static inline CEntity *ControlledEntity(CEntityCtrl *ctrl)
{
    return ctrl ? ctrl->m_entity : 0;
}

/* the SEAL's view state (zseal.h's CZSealBody::m_zoomstate at 0x200, SOCOM 1's 0x160: SOCOM II's
 * thirteen states, a signed byte enum; the entity is the body's first base) */
static inline ZOOMSTATE ZoomState(CEntity *e)
{
    return ((CZSealBody *)e)->m_zoomstate;
}

/* a round fired: a projectile numbered for the tracers, the weapon's fire animation (the zoomed one
 * while the gunner looks through the scope) started at the fire point with the turret's velocity,
 * the AI's aim spread, the weapon's virtual Fire from the fire point, the fire timer reset (SOCOM 1's
 * Fire; Tick's call when the fire timer runs out). The gunner's test is a controller local tested
 * twice (the target's `beqz v0; beqz v0` on one load: through IsControlled() it is reloaded, through
 * a `c ? c->m_entity : 0` inline the null is materialised) and the flag is set to an int 1 (`andi
 * a1,t0,0xff` off the 1 the tracer index stored; `true` is a daddiu of its own).
 * Byte-exact since the weapons' round 24 by the SEALs' round-34 rule (an argument needing a no-op
 * conversion is evaluated first): the virtual's shooter parameter is an INT, so the unsigned m_id
 * is converted and its load (t3) goes ahead of the node's (a1) -- as unsigned it came after. Before
 * (rounds 15-21): the id or the node in a local, an inline wrapper in either parameter order,
 * accessors, the weapon in a local, `false` for the last word */
void CTurret::Fire()
{
    if (!m_weapon || m_weapon->m_ID == EQUIP_NONE)
        return;

    CZAmmo *ammo = m_ammoType ? m_ammoType : m_weapon->GetDefaultAmmo();
    CZProjectile *p = CZWeapon::m_pProjectilelist->GetNextFreeProjectile();

    if (!p)
        return;
    p->m_flyout_idx = 1;
    p->m_tracer_count = ++m_shots;
    p->SetUseFlyout(false);
    p->SetIsPlayer(false);

    bool zoomed = false;
    CEntityCtrl *c = m_control;

    if (c && c && c->m_entity && ZoomState(c->m_entity) > ZOOMSTATE_3RDPERSON)
        zoomed = 1;

    CZAnim *anim = m_weapon->GetFireAnim(zoomed);
    const CPnt3D *pos = &m_380;

    if (anim)
        anim->ActivateArg(3, 3, m_288, 5, &CPnt3D::zero, 6, &m_velW, 0);

    CPnt3D dir = m_38c;

    if (GetFlag(2))
        ((CAiTarget *)&m_target)->ModifyAimDir(&dir, m_aiParams.accuracy, 0.267949f);
    m_weapon->Fire(m_node, ammo, pos, &dir, &CPnt3D::zero, p, m_id, 0);
    ResetTimer(m_fireTimer);
}

/* a rate moved toward a step, at most the limit either way: down only while the step is below
 * it, up only while above, zero for no step (inline; the name ours) */
static inline void SlewRate(float &rate, float step)
{
    float limit = 1.2f;

    if (step < 0.0f) {
        float s = step < -limit ? -limit : step;

        if (s < rate)
            rate = s;
    } else if (step > 0.0f) {
        if (step > limit)
            step = limit;
        if (step > rate)
            rate = step;
    } else {
        rate = 0.0f;
    }
}

/* the third and fourth throttles' rates slewed toward their steps, 1.2 at most (new in SOCOM II,
 * not named: Tick calls it, out of line -- pinned) */
#pragma auto_inline off
extern "C" void func_003A78E0(CTurret *t, float dT)
{
    SlewRate(t->m_3a8, t->m_3b4 - t->m_3b0);
    SlewRate(t->m_3ac, t->m_3bc - t->m_3b8);
}
#pragma auto_inline reset

/* the yaw and pitch toward a direction in the turret's frame (0x3A8910, not written) */
extern "C" bool func_003A8910(CTurret *t, const CPnt3D *dir, float *yaw, float *pitch);

/* the yaw and pitch toward a point: the direction to it from the fire point, unit length, into the
 * turret's frame; straight ahead (-z) without one (new in SOCOM II, not named: the SEALs' vehicle
 * state asks it for the point it aims at) */
extern "C" void func_003A8BD0(CTurret *t, const CPnt3D *target, float *yaw, float *pitch)
{
    CPnt3D dir;

    if (target) {
        CPnt3D d = *target - t->m_380;

        t->m_398 = d;
        t->m_398.Normalize();
        TransformVectors(&t->m_340, &t->m_398, &dir, 1);
    } else {
        dir = CPnt3D::unit_nz;
    }
    func_003A8910(t, &dir, yaw, pitch);
}

/* the aim's statics (the unit's data, 8-byte spaced): the dot's ceiling (1), the cosine of ten
 * degrees inside which the aim slows, the slowed step's scale (1), and the clamps' bounds (-1, 1)
 * of the yaw's and the pitch's */
extern "C" float data_003E07E8;
extern "C" float data_003E07F0;
extern "C" float data_003E07F8;
extern "C" const float data_003E0838;
extern "C" const float data_003E0840;
extern "C" const float data_003E0848;
extern "C" const float data_003E0850;

/* the yaw and pitch toward a direction in the turret's frame (0x3A8910; the name ours): the
 * direction's heading against the yaw joint's -z axis, its elevation against the pitch joint's
 * rows -- each nothing once on it, slowed (the cross product, clamped) within ten degrees, else
 * the full step toward it -- times the definition's rates.
 * Settled on the way: the sign step tests the cross product still in its register (a `cross`
 * variable the clamp's copy starts from) and is `cross >= 0 ? 1 : -1` (the target's bc1t to -1);
 * `cross < 0 ? -1 : 1` or an if/else branch the other way (11 more). The weapons' round 25, by the
 * engine core's round-15 rule (an address-taken local read twice keeps its field addresses in
 * registers unless one reader goes through a reference inline): the axis negated in place through
 * AimNeg3(float *, const CPnt3D &) reads and writes it sp-relative, the target's size (round 24's
 * forms -- three statements, the three-float constructor, a pointer inline, the axis returned by
 * value -- kept &z.y/&z.z in a0/a1, 2 instructions long; a reference-returning or field-wise
 * reference inline stays long); the cosine declared ahead of the sine gives the target's f22/f21,
 * the negated sine and cosine named floats its f5/f4.
 * BYTE-EXACT since the weapons' round 40 (build/scratch/wep/v_aim40*.py), by two shapes. The negation:
 * of 432 declaration, assignment, store and dot orders (v_aim40c.py) only x, y, z assigned and the stores
 * z, x, y (or z, y, x) give the target's schedule -- the y-first loads and stores and the forwarded z.z
 * are the scheduler's work on that order, not the source's. The pitch half: r[2] and r[1] as named
 * locals -- the common-subexpression temporaries numbered r[2] after d.y's, where the target's f5 wants
 * it coloured later. Before: OPEN, 19 instructions, the target's size: the negation's schedule -- the target loads y, x, z,
 * stores y, x, z and forwards z.z to the dot (`mov.s`), reloading only z.x; here the stores end on
 * y and both are reloaded (the inline's declaration and store orders change nothing) -- and the
 * pitch half's d.y in f5 where the target has f3. Round 36 (build/scratch/wep/v_aim36*.py): the
 * negated sine and cosine computed before the negation (before z or before AimNeg3) or AimNeg3
 * returning its z for the dot and cross put the z store next to its first use, so z.z is no
 * longer reloaded (the target forwards it through a `mov.s`) -- but the loads then go x, y, z and
 * x's reload moves ahead of the z store: 29 off, the right size */
static inline void AimNeg3(float *r, const CPnt3D &p)
{
    float x, y, zz;

    x = -p.x;
    y = -p.y;
    zz = -p.z;
    r[2] = zz;
    r[0] = x;
    r[1] = y;
}

extern "C" bool func_003A8910(CTurret *t, const CPnt3D *dir, float *yaw, float *pitch)
{
    CPnt3D d = *dir;
    float len = sqrtf(d.x * d.x + d.z * d.z);
    float c;
    float s = 0.0f;

    if (s == len)
        c = 1.0f;
    else {
        c = -d.z / len;
        s = -d.x / len;
    }
    CMatrix m;

    m.SetIdentity();
    CPnt3D z = *(CPnt3D *)t->m_yawNode->m_matrix.m_matrix[2];

    AimNeg3((float *)&z, z);
    float ns = -s;
    float nc = -c;
    float dot = z.x * ns + z.z * nc;
    float cross = z.z * ns - z.x * nc;
    float yv = cross;

    if (dot > data_003E07E8)
        yv = 0.0f;
    else if (dot > data_003E07F0) {
        yv *= data_003E07F8;
        _saturate<float>(&yv, data_003E0838, data_003E0840);
    } else
        yv = cross >= 0.0f ? 1.0f : -1.0f;
    *yaw = t->m_def->m_yawRate * yv;

    float inv = 1.0f / sqrtf(len * len + d.y * d.y);
    float h = len * inv;
    float v = d.y * inv;
    const float *r = t->m_pitchNode->m_matrix.m_matrix[1];
    float rz = r[2];
    float ry = r[1];
    float dot2 = rz * v + ry * h;
    float cross2 = rz * -h - -ry * v;
    float pv = cross2;

    if (dot2 > data_003E07E8)
        pv = 0.0f;
    else if (dot2 > data_003E07F0) {
        pv *= data_003E07F8;
        _saturate<float>(&pv, data_003E0848, data_003E0850);
    } else
        pv = cross2 >= 0.0f ? 1.0f : -1.0f;
    *pitch = t->m_def->m_pitchRate * pv;
    return true;
}

/* the AI's target's validity test (OVL2 0x60A850, the kit lane's) -- declared again below */
extern "C" bool func_0060A850(void *target);

/* the sweep's threshold: the aim's dot with the rest direction past which an auto-scanning turret
 * heads for its other yaw limit (0x3E0858, initialised data; not named) */
extern "C" float data_003E0858;

/* a point copied field by field through its address (ours, as the weapons' CopyPoint: a ternary
 * source is re-evaluated at each field) */
static inline void CopyPoint(CPnt3D *dst, const CPnt3D *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

/* a word's mask set or cleared (CTurret::SetFlag's shape, on another word; ours) */
static inline void SetBits(int &f, int mask, bool on)
{
    f &= ~(on ? 0 : mask);
    f |= on ? mask : 0;
}

/* the AI's aim (SOCOM II's: Tick's for an AI-held turret, flag 2): at a valid target, the aim the
 * target's point's direction from the firing point, turned into the yaw frame; without one, an
 * auto-scanning turret (flag 0x10) sweeps -- once its aim is past the threshold of the rest direction
 * it turns for the other yaw limit (the bit at 0x240 toggled each time), else it keeps its aim; with
 * neither, straight ahead. Then the yaw and pitch rates toward it (0x3A8910) */
extern "C" void func_003A84E0(CTurret *t)
{
    CPnt3D dir;

    if (func_0060A850(&t->m_target)) {
        CPnt3D pos;

        (*(CEntity **)&t->m_target)->GetTargetPosW(&pos);
        t->m_398 = pos - t->m_380;
        t->m_398.Normalize();
        TransformVectors(&t->m_340, &t->m_398, &dir, 1);
    } else if (t->m_flags & 0x10) {
        if (Dot(t->m_398, t->m_38c) > data_003E0858) {
            const TURRET_LIMIT_TRIG &trig = t->m_def->m_yawTrig;
            CPnt3D a(-trig.m_sinmin, 0.0f, -trig.m_cosmin);
            CPnt3D b(-trig.m_sinmax, 0.0f, -trig.m_cosmax);
            bool first = (t->m_240 & 1) != 0;

            CopyPoint(&dir, first ? &a : &b);
            SetBits(t->m_240, 1, !first);
            TransformVectors(&t->m_300, &dir, &t->m_398, 1);
        } else
            TransformVectors(&t->m_340, &t->m_398, &dir, 1);
    } else {
        t->m_398 = CPnt3D::unit_nz;
        dir = CPnt3D::unit_nz;
    }
    func_003A8910(t, &dir, &t->m_3a8, &t->m_3ac);
}

/* (called, never inlined: ~CTurret calls it). Its remove_copy instance (0x3AB9A0) is byte-exact.
 * Once OPEN (byte-exact since), 12 bytes short: the same calls and loop, but the target builds one end() temporary first
 * (sp+76) and serves both std::remove's last and erase's last from it, std::remove's result in a
 * slot of its own (sp+72) copied into erase's parameters; here end() is built twice (and with `e`
 * a named local the temporaries' copies fold away: 0x11C/0x100). Tried: the end in a local, the
 * result in a local, begin() in a local, this->end(), a copy of the pointer */
/* the AI's target's validity test (OVL2 0x60A850, the kit lane's) */
extern "C" bool func_0060A850(void *target);

/* the perception's range (OVL2 0x53AF30, ai_perception.cpp's static) */
class CAiPerception {
public:
    static void SetMaxRange(float range);
};

/* the viewer's record the visibility update reads (ai_target.cpp's 0x60AFA0 and 0x60AA20: the
 * entity, its AI parameters, a flag -- the names ours) */
struct CAiViewer {
    /* the flag cleared ahead of the two pointers (the target's first byte store precedes them;
     * stored after them, both byte stores follow) */
    CAiViewer(CEntity *ent, void *params) : m_flag(false)
    {
        m_ent = ent;
        m_params = params;
    }

    CEntity *m_ent;   // 0x0
    void *m_params;   // 0x4
    /* the eye, worked out on first use (inline; the name ours) */
    const CPnt3D &Eye()
    {
        if (!m_flag) {
            m_ent->GetHeadPosW(&m_eye);
            m_flag = true;
        }
        return m_eye;
    }

    CPnt3D m_eye;   // 0x8: the entity's head, worked out on first use (the target scan's)
    bool m_flag;   // 0x14: the eye is worked out
};

/* a target's visibility updated from its finished ray (OVL2 0x60AFA0), the target taken on or
 * dropped (OVL2 0x3A7EB0's, a draft: the turret's own), and the held target refreshed from its
 * entry (OVL2 0x60A6A0) */
extern "C" bool func_0060AFA0(void *viewer, CTarget *t);
extern "C" void func_003A7EB0(CTurret *t, CTarget *target);
extern "C" void func_0060A6A0(void *target, CTarget *t);
/* the target lost: none valid held, or a valid one not held unseen for three seconds (inline:
 * 0x3A82C0 tests it twice, 0x3A7FA0 returns its negation -- the name ours) */
static inline bool TargetLost(CTurret *t)
{
    bool lost = true;

    if (func_0060A850(&t->m_target)) {
        if (!(t->m_targetFlags & 0x200))
            lost = ((CAiTarget *)&t->m_target)->GetTimeSinceLastSighting() > 3.0f;
        else
            lost = false;
    }
    return lost;
}

/* the target held is this entry's entity (none: no target held -- inline; the name ours) */
static inline bool HoldsTarget(CTurret *t, CTarget *x)
{
    return x ? *(CEntity **)&t->m_target == x->m_ent : !*(CEntity **)&t->m_target;
}

/* the targets looked over (new in SOCOM II, not named: PrePostTick calls it under AI control): the
 * perception's range set from the AI parameters' visual range; each entry's visibility updated and
 * its visible bit (0x200) set to it; a visible entry taken on while the target held is lost, else
 * the entry that is the held target dropped once lost or refreshed. The list is a reference taken
 * before the range is set (kept in s1, its address in the call's delay slot); the lost test is an
 * inline returning `lost` (through 0x3A7FA0's `!` MW materialises it, sltu/xori) */
extern "C" void func_003A82C0(CTurret *t)
{
    CAiViewer v(t, (char *)t + Z_OFS(0x204, 0x1f8));

    v.m_flag = false;
    CTargetList &targets = t->m_targets;

    CAiPerception::SetMaxRange(t->m_aiParams.visual_range);
    for (CTargetList::iterator it = targets.begin(); it != targets.end(); ++it) {
        bool vis = func_0060AFA0(&v, &*it);

        if (vis)
            (*it).m_flags |= 0x200;
        else
            (*it).m_flags &= ~0x200;
        if (vis && TargetLost(t))
            func_003A7EB0(t, &*it);
        else if (HoldsTarget(t, &*it)) {
            if (TargetLost(t))
                func_003A7EB0(t, 0);
            else
                func_0060A6A0(&t->m_target, &*it);
        }
    }
}

/* a target taken on or dropped (0x3A7EB0; the name unknown): the entry that is the target already
 * held marked visible (0x200) and refreshed; else the held one's entry looked up, and the entry (or
 * none) made the AI's target. Without a valid target an auto-scanning turret (flag 0x10) aims down
 * its 45-degree sweep (x and z -0.707107: 0xBF3504F7). Written for the port, M3: its draft read the target and the flags at MW's
 * offsets (CTurret is a CEntity, 0xC smaller on the host). Called out of line: pinned */
#pragma auto_inline off
extern "C" void func_003A7EB0(CTurret *t, CTarget *target)
{
    if (target && HoldsTarget(t, target)) {
        target->m_flags |= 0x200;
        func_0060A6A0(&t->m_target, target);
    } else {
        if (func_0060A850(&t->m_target))
            t->m_targets.FindTarget(*(CEntity **)&t->m_target);
        ((CAiTarget *)&t->m_target)->SetTarget(target);
    }
    if (!func_0060A850(&t->m_target) && (t->m_flags & 0x10)) {
        t->m_398.x = -0.70710701f;
        t->m_398.y = 0.0f;
        t->m_398.z = -0.70710701f;
    }
}
#pragma auto_inline reset

/* the AI's half of the turret's PreTick (0x3A88C0): the fire bit (4) cleared, the target kept in
 * sight (0x3A7A40), the fire control run (0x3A8030). Written for the port, M3: its draft cleared the
 * bit at MW's 0x3A4 and called the sight test without the turret (the EE's a0 passed on). PreTick
 * calls it out of line: pinned */
extern "C" void func_003A7A40(CTurret *t);
extern "C" void func_003A8030(CTurret *t, float dT);

#pragma auto_inline off
extern "C" void func_003A88C0(CTurret *turret, float dT)
{
    turret->m_flags &= ~4;
    func_003A7A40(turret);
    func_003A8030(turret, dT);
}
#pragma auto_inline reset

/* the line of fire to the target clear (OVL2 0x609DF0, ai_util.cpp's) */
namespace ai {
bool CheckLineOfFire(const CEntity *self, const CTarget *target, float radius);
}

/* the AI's fire control (new in SOCOM II, not named: 0x3A88C0 runs it each PreTick after the aim):
 * the target kept current; with the AI on and a target held, the cycle restarted (and no shot)
 * while the aim lies outside the parameters' cone (the turret's AI parameters at 0x204), else a
 * shot due while the cycle is up and its clock run down; a due shot with a clear line of fire sets
 * the fire bit (4), and a cycle run out is restarted. The cone's cosine is a local of its own: in
 * the compare MW expands the inline Dot ahead of the call (f21 saved, 0x14 long) whichever side the
 * call is written on; `fire = timer > marker` gives the target's li/move pair (`!(<=)` adds xori) */
extern "C" void func_003A8030(CTurret *t, float dT)
{
    ((CAiTarget *)&t->m_target)->Tick(t, dT);
    if (t->m_flags & 8) {
        bool held = func_0060A850(&t->m_target) && (t->m_targetFlags & 0x200);

        if (held) {
            bool fire;
            float cone = ((AI_PARAMS *)((char *)t + Z_OFS(0x204, 0x1f8)))->GetAimConeCos();

            if (Dot(t->m_398, t->m_38c) < cone) {
                t->m_trigger.Restart();
                fire = false;
            } else {
                fire = t->m_trigger.m_timer > t->m_trigger.m_marker;
                t->m_trigger.m_timer -= dT;
            }
            if (fire && ai::CheckLineOfFire(t, (CTarget *)&t->m_target, 10.0f))
                t->m_flags |= 4;
            if (t->m_trigger.m_timer <= 0.0f)
                t->m_trigger.Restart();
        }
    }
}

/* the turret's target in sight: a valid target held (bit 9), or seen within the last three seconds
 * (new in SOCOM II, not named: CTTurret::Tick asks it; the SEALs' hostile anchor makes the same
 * test, the held arm last) */
extern "C" bool func_003A7FA0(CTurret *t)
{
    return !TargetLost(t);
}

/* the teams shared (inline: the turret's mask through a reference -- the target keeps its address
 * across the walk; the name ours) */
static inline bool SharesTeam(const unsigned int *team, const CEntity *e)
{
    return (*team & e->m_team) != 0;
}

/* whether a point lies in the view cone (SOCOM 1's CAiCone::ContainsPoint, inline here: the apex and
 * the vector's home handed in), the vector to it and its depth along the cone kept */
static inline bool ConeContains(CTurret *t, const CPnt3D *p, const CPnt3D *apex, CPnt3D *vec)
{
    p->Sub(apex, vec);
    float dot = t->m_270.x * t->m_coneVec.x + t->m_270.y * t->m_coneVec.y + t->m_270.z * t->m_coneVec.z;
    t->m_coneDot = dot;
    if (dot <= 0.0f || dot > t->m_254)
        return false;
    float k = dot * t->m_260;
    float r = t->m_25c + k * t->m_258;

    if ((t->m_coneVec.z * t->m_coneVec.z + (t->m_coneVec.x * t->m_coneVec.x + t->m_coneVec.y * t->m_coneVec.y)) -
            dot * dot <= r * r)
        return true;
    return false;
}

/* the targets' rays (new in SOCOM II, not named: 0x3A88C0 calls it under AI control -- the SEALs'
 * _GetTargetPerception's twin): each live enemy within the visual range, not nearer than 10, in the
 * view cone gets a ray from the turret's head to its point requested of the DI pool (a request of its
 * own made and listed, or the one it has re-aimed); any other loses its visible bit and its
 * request. The viewer record is 0x3A82C0's CAiViewer (the target builds it at sp+192, its flag
 * stored twice). The three addresses the target holds across the walk -- the turret's team word
 * (s7), the cone's vector (s8) and its apex (spilled to sp+176: Sub's arguments) -- are VARIABLES
 * (round 29: MW substitutes an inline's pointer or reference parameter bound to `&t->m_x`), computed
 * in the loop's preheader after the `begin != end` guard: the guard written by hand around a do-while
 * with the three declared inside it (round 30: as locals before a `for` they come before the guard,
 * declared in its body MW stops rotating the loop). Byte-exact since the weapons' round 30, open
 * since round 25, by four more things: RequestRay's real body (the get, the set-up and push_back as
 * inlines, the CPnt3D copies plain assignments: its expanded size cuts it to one level, as in the
 * target, so all four are called and the three copies follow the scan); its slot an `int &` (the
 * target field is an int: the int-to-pointer copy into the address-taken `d` is not forwarded to
 * the next read, the target's `sw v0; lw v0`); the slot and node pointers given dead first
 * definitions at the top (MW numbers a variable at its first definition: `tools/igreplay.py
 * --move` found the numbering t < slot < node < targets < e < it), the cone's dot a named local
 * (numbered before the expression's temporaries: $f6) and the radius' product one too (its operand
 * order); the range read before the viewer is built (its load ahead of the viewer's stores) */
extern "C" void func_003A7A40(CTurret *t)
{
    int *slot = 0;
    CNode *node = 0;
    float range = t->m_aiParams.visual_range * t->m_aiParams.visual_range;
    CAiViewer v(t, (char *)t + Z_OFS(0x204, 0x1f8));

    v.m_flag = false;
    CTargetList &targets = t->m_targets;
    CTargetList::iterator it = targets.begin();

    if (it != targets.end()) {
        const unsigned int *team = &t->m_team;
        CPnt3D *vec = &t->m_coneVec;
        const CPnt3D *apex = &t->m_264;

        do {
            CEntity *e = it->m_ent;
            bool seen = false;

            if (e && e->m_isAlive && !SharesTeam(team, e) && it->m_distSq <= range &&
                !(it->m_distSq < 100.0f) && ConeContains(t, &e->m_posW, apex, vec))
                seen = true;
            if (seen) {
                CPnt3D pos;

                e->GetTargetPosW(&pos);
                slot = &it->m_unk28;
                const CPnt3D &eye = v.Eye();
                node = e->GetNode();
                RequestRay(*slot, eye, pos, t, node, e);
            } else {
                it->m_flags &= ~0x200;

                CDiPool::dir *d = (CDiPool::dir *)it->m_unk28;
                CDiPool::dir **p = (CDiPool::dir **)&it->m_unk28;

                if (d)
                    d->Drop();
                *p = 0;
            }
            ++it;
        } while (it != targets.end());
    }
}

#pragma auto_inline off
void CTurretList::Remove(CTurret *turret)
{
    iterator e = end();
    iterator i = std::remove(begin(), e, turret);

    erase(i, e);
}
#pragma auto_inline reset

/* STAND-IN for a dead-stripped original (no row in the map: it scores as no-target). The insert
 * (0x3ABD90) inlines its temporary's destruction -- the deleter's destructor, with clear inside --
 * which the template tail does only for members generated before it, i.e. requested by the unit's
 * own code; nothing left in the image clears or destroys a vector of definitions, which fits an own
 * function the linker stripped (the integrator's measurement on veh_vehicle.cpp's 0x3AF040) */
void DeadTurretDefinitionsKill()
{
    CTurret::m_turret_def.clear();
    std::vector<CTurretDef> tmp;
}

/* insert<CTurretDef> 0x3ABD90's end numbered before m: include/vector's __insert_end_pointer, a marked modelling device (the AI
 * core's round 37 measured this opt-in, +1 and nothing lost in this unit; what the original wrote is not found) */
namespace std { template <> struct __insert_end_pointer<CTurretDef> { enum { value = 1 }; }; }
