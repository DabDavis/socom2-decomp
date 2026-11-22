/* zanim_cmd_tick.cpp -- the ZAnim commands' per-frame handlers (OVL1 0x25D230-...). A handler
 * gets its command record -- a _zanim_cmd_hdr and the command's own fields after it -- and the
 * frame time, and returns whether the interpreter may go on to the next command. The unit name
 * is SOCOM 1's (__sinit_zanim_cmd_tick.cpp; the press beta's asserts); the command records'
 * layouts are read off the handlers. Defined in reverse of their image order (-inline deferred). */

#include <stdio.h>
#include <string.h>
#include <iostream>   /* (its pair is all __sinit_zanim_cmd_tick.cpp builds, 0x3FFB70) */

#if !Z_PORT   /* the port: the host emits no out-of-line copy of zanim_anim.cpp's, so it inlines them */
#define ZANIM_ARG_CTORS_CALLED
#endif
#include "zanim.h"
#include "../zcamera/zcamera.h"
#include "../znode/node_world.h"
#include "../znode/vis_ripple.h"
#include "../znode/vis_texfx.h"


/* OBJECT_AIM's tick: turn a node from one orientation to another over a time on the
 * command's clock */
struct zanim_cmd_aim {
    _zanim_cmd_hdr hdr;
    unsigned short flags;           /* 1: keep the axes 2/4/8 name (x/y/z) from the forward */
    unsigned char node;
    unsigned char target;
    PNT3D at;                       /* 0x8: in the target node's frame */
    PNT3D forward;                  /* 0x14: in the node's frame */
    CQuat from;                     /* 0x20 */
    CQuat to;                       /* 0x30 */
    float time;                     /* 0x40 */
};

/* OBJECT_AIM's begin: the turn that takes the node's forward onto the line to a point in the
 * target node's frame, as the tick's from and to orientations */
extern "C" void func_002634A0(_zanim_cmd_hdr *hdr)
{
    zanim_cmd_aim *cmd = (zanim_cmd_aim *)hdr;
    CZAnim *anim = ZAnim.m_CurAnim;
    CNode *node = anim->GetNode(cmd->node, false);
    CNode *target = anim->GetNode(cmd->target, false);

    if (node && target) {
        CMatrix m;
        CMatrix *inv = 0;

        if (node->m_parent) {
            node->m_parent->BuildMTW(m);
            Vu0MatrixInverseWithUniformScale(&m, &m);
            inv = &m;
        }
        CPnt3D origin(0.0f, 0.0f, 0.0f);

        node->m_matrix.Transform(&origin, 1);
        CPnt3D fwd(cmd->forward.x, cmd->forward.y, cmd->forward.z);

        node->m_matrix.Transform(&fwd, 1);
        CPnt3D at(cmd->at.x, cmd->at.y, cmd->at.z);

        target->TransformToWorld(at);
        if (inv)
            inv->Transform(&at, 1);
        fwd.Sub(&origin, &fwd);
        fwd.Normalize();
        at.Sub(&origin, &at);
        at.Normalize();
        if (cmd->flags & 1) {
            if (cmd->flags & 2)
                at.x = fwd.x;
            if (cmd->flags & 4)
                at.y = fwd.y;
            if (cmd->flags & 8)
                at.z = fwd.z;
        }
        CQuat turn;

        turn.Align(fwd, at);
        turn.Normalize();
        CQuat cur;

        node->GetRotation(&cur);
        CQuat to;

        to = turn * cur;                    /* (assigned: the temporary's copy is kept) */

        to.Normalize();
        cmd->from = cur;
        cmd->to = to;
    }
}

extern "C" bool func_002633A0(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_aim *cmd = (zanim_cmd_aim *)hdr;
    CNode *node = ZAnim.m_CurAnim->GetNode(cmd->node, false);
    bool done = true;

    if (node) {
        float step = *dT;
        float t = ZAnim.m_CurSeq->cmd_timer;

        if (!(step + t <= cmd->time)) {
            step = cmd->time - t;
            *dT -= step;
        } else {
            *dT = 0.0f;
            done = false;
        }
        if (done)
            node->SetRotation(cmd->to);
        else {
            CQuat q;

            cmd->from.Slerp(&cmd->to, (step + ZAnim.m_CurSeq->cmd_timer) / cmd->time, &q);
            node->SetRotation(q);
        }
    }
    return done;
}

extern "C" void func_00269170(CPnt3D *dir, zdb::CNode *node);
zdb::IntersectStruct *ftsGetAltitudeApprox(const CPnt3D *p, float h, bool exact);

/* a material's extension (int_material.h's: _zrdr's stand-ins keep that header out of this unit) */
class CMaterialEx {
public:
    /* OBJECT_MOTION's tick materialises it (the name ours) */
    bool GetLiquid() const
    {
        if (m_liquid)
            return true;
        return false;
    }

    unsigned char _0[0x3c];
    unsigned int m_volumetric : 1;   // 0x3c
    unsigned int m_liquid : 1;
};

class CMaterialExArray {
public:
    static CMaterialEx *GetMaterialEx(unsigned int i)
    {
        if (i >= m_materialex_list.size())
            i = 0;
        return m_materialex_list[i];
    }

    static std::vector<CMaterialEx *> m_materialex_list;
};

/* OBJECT_MOTION: a node thrown: a velocity (flag 8), a heading (0x10), the anim's arguments
 * (0x1000, 0x2000, 0x4000, 0x800), each with a random spread when the record has one (the offset at
 * 0x7A); the tick flies it. The record's layout read off the handlers, as SOCOM 1's (a word longer
 * here). */
struct zanim_cmd_motion {
    _zanim_cmd_hdr hdr;
    unsigned int flags;             /* 0x4 */
    unsigned char node;             /* 0x8 */
    unsigned char ref;              /* 0x9: the node the heading is in */
    unsigned char seq;              /* 0xa: the sequence the first bounce starts */
    unsigned char sound;            /* 0xb: its sound */
    float fade;                     /* 0xc: the sound's fade speed */
    float gravity;                  /* 0x10: the set's gravity's multiple */
    float _14;
    float arg_scale;                /* 0x18 */
    unsigned char _1c;
    char surf_count;                /* 0x1d */
    short surfaces;                 /* 0x1e: the surface list's offset */
    short vel_rand;                 /* 0x20 */
    short heading_range;            /* 0x22 */
    CPnt3D vel;                     /* 0x24 */
    CPnt3D acc;                     /* 0x30 */
    CPnt3D cur_vel;                 /* 0x3c */
    CPnt3D cur_acc;                 /* 0x48 */
    CPnt3D dir;                     /* 0x54 */
    float bounce;                   /* 0x60 */
    float probe;                    /* 0x64 */
    CPnt3D rot;                     /* 0x68 */
    short alpha;                    /* 0x74 */
    short spin;                     /* 0x76 */
    short scale;                    /* 0x78 */
    short spread;                   /* 0x7a */
    float time;                     /* 0x7c */
};

/* a random value in [0, 1) (rand()'s full range scaled, as the other handlers write it out) */
static inline float Rand01()
{
    return rand() * 4.656613e-10f;
}

/* the current set's gravity (an accessor: read ahead of the product, its operands kept) */
static inline float CurSetGravity()
{
    return ZAnim.m_CurAnimSet->m_gravity;
}

/* a level over TransformVectors: its two vectors below the other call's in the frame */
static inline void TransformVectorInPlace(const CMatrix *m, CPnt3D *p)
{
    TransformVectors(m, p, p, 1);
}

void zAnimObjectMotionBegin(_zanim_cmd_hdr *hdr)
{
    CPnt3D spreadDir;
    zanim_cmd_motion *cmd = (zanim_cmd_motion *)hdr;
    CZAnim *anim = ZAnim.m_CurAnim;
    CNode *node = anim->GetNode(cmd->node, false);

    if (!node)
        return;
    if (!(cmd->flags & 1))
        cmd->time = 0.0f;

    bool spread = false;
    float a, b;

    if (cmd->spread > 0) {
        float *v = (float *)((char *)cmd + cmd->spread);
        float *r;

        spread = true;
        r = v + 4;
        float heading = v[0] + r[0] * Rand01();
        float pitch = v[1] + r[1] * Rand01();

        a = v[2] + r[2] * Rand01();
        b = v[3] + r[3] * Rand01();
        zAnimHeadingToDir(&spreadDir, heading, pitch);
    }
    if (cmd->flags & 8) {
        float *v = (float *)((char *)cmd + cmd->vel_rand);

        if (cmd->flags & 0x1000) {
            CPnt3D *arg = anim->GetArgOf(CZAnimArg::TYPE_VEL);

            if (arg) {
                if (spread) {
                    CPnt3D p;

                    p = *arg + spreadDir;
                    cmd->vel = p * (v[2] + a);
                    cmd->acc = p * (v[3] + b);
                } else {
                    cmd->vel = *arg * v[2];
                    cmd->acc = *arg * v[3];
                }
            }
        } else if ((cmd->flags & 0x2000) || (cmd->flags & 0x4000)) {
            CPnt3D *arg = anim->GetArgOf(CZAnimArg::TYPE_DIR);

            if (arg) {
                CPnt3D d(arg->x, arg->y, arg->z);

                if (cmd->flags & 0x8000)
                    d.Normalize();
                if (cmd->flags & 0x4000) {
                    CPnt3D *plane = anim->GetArgOf(CZAnimArg::TYPE_VEL);

                    if (plane)
                        d.Reflect(plane);
                }
                if (cmd->flags & 0x20000) {
                    CMatrix m;

                    node->BuildMTW(m);
                    Vu0MatrixInverseWithUniformScale(&m, &m);
                    TransformVectorInPlace(&m, &d);
                }
                if (spread) {
                    CPnt3D e;

                    e = spreadDir * d.Length();
                    d = d + e;
                    cmd->vel = d * (v[2] + a);
                    cmd->acc = d * (v[3] + b);
                } else {
                    cmd->vel = d * v[2];
                    cmd->acc = d * v[3];
                }
            }
        } else if (cmd->ref != 0) {
            CNode *ref = ZAnim.m_CurAnim->GetNode(cmd->ref, false);

            if (ref) {
                CPnt3D d(cmd->dir);

                func_00269170(&d, ref);
                if (spread) {
                    CPnt3D e;

                    e = d + spreadDir;
                    cmd->vel = e * (v[2] + a);
                    cmd->acc = e * (v[3] + b);
                } else {
                    cmd->vel = d * v[2];
                    cmd->acc = d * v[3];
                }
            }
        }
        memcpy(&cmd->cur_vel, &cmd->vel, 12);
        memcpy(&cmd->cur_acc, &cmd->acc, 12);
    }
    if (cmd->flags & 0x10) {
        float *v = (float *)((char *)cmd + cmd->vel_rand);
        float *r = (float *)((char *)cmd + cmd->heading_range);
        float heading = v[0] + r[0] * Rand01();
        float pitch = v[1] + r[1] * Rand01();
        float s = v[2] + r[2] * Rand01();
        float t = v[3] + r[3] * Rand01();

        zAnimHeadingToDir(&cmd->dir, heading, pitch);
        CPnt3D d;

        d = cmd->dir;
        if (cmd->ref != 0) {
            CNode *ref = ZAnim.m_CurAnim->GetNode(cmd->ref, false);

            if (ref)
                func_00269170(&d, ref);
        }
        if (spread) {
            CPnt3D e;

            e = spreadDir + d;
            cmd->vel = e * (s + a);
            cmd->acc = e * (t + b);
        } else {
            cmd->vel = d * s;
            cmd->acc = d * t;
        }
        memcpy(&cmd->cur_vel, &cmd->vel, 12);
        memcpy(&cmd->cur_acc, &cmd->acc, 12);
    }
    if (cmd->flags & 2)
        cmd->cur_acc.y += cmd->gravity * CurSetGravity();
    if (cmd->flags & 0x100) {
        char *q = (char *)cmd + cmd->spin;

        memcpy(q + 24, q, 12);
        node->GetRotation(&cmd->rot);
    }
    if ((cmd->flags & 0x200) || (cmd->flags & 0x400)) {
        char *q = (char *)cmd + cmd->alpha;

        memcpy(q + 8, q, 4);
    }
    if (cmd->flags & 0x800) {
        CPnt3D *arg = ZAnim.m_CurAnim->GetArgOf(CZAnimArg::TYPE_DIR);

        if (arg) {
            if (cmd->flags & 0x20000) {
                CMatrix m;
                CPnt3D d;

                node->BuildMTW(m);
                Vu0MatrixInverseWithUniformScale(&m, &m);
                TransformVectors(&m, arg, &d, 1);
                cmd->cur_vel = cmd->cur_vel + d * cmd->arg_scale;
            } else
                cmd->cur_vel = cmd->cur_vel + *arg * cmd->arg_scale;
        }
    }
    if (cmd->flags & 0x10000) {
        char *q = (char *)cmd + cmd->scale;

        memcpy(q + 24, q, 12);
    }
}

/* the texture sequence's other form: a list of handles, its clear and its add (zparticle_source.cpp's) */
extern "C" void func_0032B110(Particle::Source *src);
extern "C" void func_0032AAE0(Particle::Source *src, zdb::CTexHandle *tex);

/* PARTICLE_SOURCE's record: flags, a second word of flags, the source, the node, the sequences' counts and the
 * values each flag sets (SOCOM 1's, the layout read off the handler) */
struct zanim_cmd_particle {
    _zanim_cmd_hdr hdr;
    unsigned int flags;             /* 0x4 */
    unsigned int flags2;            /* 0x8 */
    unsigned char name;             /* 0xc */
    unsigned char node;             /* 0xd */
    unsigned char number;           /* 0xe */
    unsigned char model;            /* 0xf */
    unsigned char num_tex;          /* 0x10 */
    unsigned char num_color;        /* 0x11 */
    unsigned char num_scale;        /* 0x12 */
    unsigned char type : 4;         /* 0x13 */
    unsigned char cloud_type : 4;
    CPnt3D offset;                  /* 0x14 */
    CPnt3D velocity;                /* 0x20 */
    CPnt3D world_velocity;          /* 0x2c */
    float perturb_vel[6];           /* 0x38 */
    float perturb_pos[6];           /* 0x50 */
    float rotation[6];              /* 0x68 */
    float period;                   /* 0x80 */
    float accel[3];                 /* 0x84 */
    float friction;                 /* 0x90 */
    float wind;                     /* 0x94 */
    float priority;                 /* 0x98 */
    float radius[2];                /* 0x9c */
    float initial_age[2];           /* 0xa4 */
    float lifespan[2];              /* 0xac */
    float near_fade[2];             /* 0xb4 */
    float far_fade[2];              /* 0xbc */
    unsigned short pos_rand;        /* 0xc4 */
    short num_periods;              /* 0xc6 */
    unsigned short tex_seq;         /* 0xc8 */
    unsigned short color_seq;       /* 0xca */
    unsigned short scale_seq;       /* 0xcc */
    unsigned short rot_ranges;      /* 0xce */
    unsigned short streak;          /* 0xd0 */
    unsigned short tint;            /* 0xd2 */
    float visual_density;           /* 0xd4 */
    float distance;                 /* 0xd8 */
};

struct zanim_particle_tex_key {
    short name;
    float fraction;
};

/* an argument of a type (GetArgPnt3D's ternary) */
static inline CPnt3D *ArgOfType(CZAnim *anim, CZAnimArg::TYPE type)
{
    return anim->m_arg_list ? anim->m_arg_list->GetPnt3D(type) : 0;
}

/* PARTICLE_SOURCE: a source's settings changed, each by its flag (SOCOM 1's; the second flag word's point
 * through the node, its reflect and normalise flags, the streak and the bounding box SOCOM II's or moved) */
bool zAnimParticleSourceTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_particle *cmd = (zanim_cmd_particle *)hdr;
    CZAnim *anim = ZAnim.m_CurAnim;
    Particle::Source *src = anim->GetParticleSource(cmd->name);

    if (src) {
        if (cmd->flags & 1) {
            if (cmd->flags & 2)
                src->SetActive(true);
            else
                src->SetActive(false);
        }
        if (cmd->type != 4) {
            src->m_drawType = cmd->type;
            if (cmd->type == 3) {
                if (cmd->streak > 0) {
                    float *v = (float *)((char *)cmd + cmd->streak);

                    src->m_streakLen = v[0];
                    src->m_streakFade = v[1];
                }
            } else if (cmd->type == 1) {
                float a, b, c, d;

                if (cmd->rot_ranges > 0) {
                    float *v = (float *)((char *)cmd + cmd->rot_ranges);

                    a = v[0];
                    b = v[1];
                    c = v[2];
                    d = v[3];
                } else {
                    b = 0.0f;
                    a = b;
                    d = b;
                    c = b;
                }
                src->m_minRot = a;
                src->m_maxRot = b;
                src->m_minRotAcc = c;
                src->m_maxRotAcc = d;
            }
        }
        if (cmd->flags & 0x10) {
            src->m_node = anim->GetNode(cmd->node, false);
            src->m_goodPos = 0;
        }

        CPnt3D pos(0.0f, 0.0f, 0.0f);
        bool moved = false;

        if (cmd->flags & 8) {
            CPnt3D *arg = ArgOfType(anim, CZAnimArg::TYPE_PNT3D);

            if (arg) {
                pos = pos + *arg;
                moved = true;
            }
        }
        if (cmd->flags & 4) {
            pos = pos + cmd->offset;
            moved = true;
        }
        if (cmd->flags & 0x20) {
            CNode *node = anim->GetNode(cmd->node, false);

            if (node) {
                CPnt3D p(0.0f, 0.0f, 0.0f);

                node->TransformToWorld(p);
                pos = pos + p;
                moved = true;
            }
        }
        if (moved && (cmd->flags2 & 8) && cmd->pos_rand > 0) {
            float *r = (float *)((char *)cmd + cmd->pos_rand);

            pos.x += r[0] + r[3] * Rand01();
            pos.y += r[1] + r[4] * Rand01();
            pos.z += r[2] + r[5] * Rand01();
        }
        if (moved) {
            src->SetOffset(pos.x, pos.y, pos.z);
            src->m_goodPos = 0;
        }
        if (cmd->flags2 & 2) {
            CPnt3D *arg = ArgOfType(anim, CZAnimArg::TYPE_VEL);

            if (arg) {
                CPnt3D v(arg->x, arg->y, arg->z);

                v.Scale(cmd->velocity.x, &v);
                src->SetLocalVelocity(v.x, v.y, v.z);
            }
        } else if (cmd->flags2 & 0x40) {
            CPnt3D *arg = ArgOfType(anim, CZAnimArg::TYPE_DIR);

            if (arg) {
                CPnt3D v(arg->x, arg->y, arg->z);

                if (cmd->flags2 & 0x400)
                    v.Normalize();
                if (cmd->flags2 & 0x100) {
                    CPnt3D *plane = ArgOfType(anim, CZAnimArg::TYPE_VEL);

                    if (plane)
                        v = v.Reflect(plane);
                }
                v.Scale(cmd->velocity.x, &v);
                src->SetLocalVelocity(v.x, v.y, v.z);
            }
        } else if (cmd->flags2 & 0x100) {
            CPnt3D *plane = ArgOfType(anim, CZAnimArg::TYPE_VEL);
            CPnt3D *arg = ArgOfType(anim, CZAnimArg::TYPE_DIR);

            if (arg) {
                CPnt3D v(arg->x, arg->y, arg->z);

                if (cmd->flags2 & 0x400)
                    v.Normalize();
                v.Scale(cmd->velocity.x, &v);
                if (plane)
                    v = v.Reflect(plane);
                src->SetLocalVelocity(v.x, v.y, v.z);
            }
        } else if (cmd->flags & 0x40)
            src->SetLocalVelocity(cmd->velocity.x, cmd->velocity.y, cmd->velocity.z);
        if (cmd->flags2 & 4) {
            CPnt3D *arg = ArgOfType(anim, CZAnimArg::TYPE_VEL);

            if (arg) {
                CPnt3D v(arg->x, arg->y, arg->z);

                v.Scale(cmd->world_velocity.x, &v);
                src->SetWorldVelocity(v.x, v.y, v.z);
            }
        } else if (cmd->flags2 & 0x80) {
            CPnt3D *arg = ArgOfType(anim, CZAnimArg::TYPE_DIR);

            if (arg) {
                CPnt3D v(arg->x, arg->y, arg->z);

                if (cmd->flags2 & 0x800)
                    v.Normalize();
                v.Scale(cmd->world_velocity.x, &v);
                src->SetWorldVelocity(v.x, v.y, v.z);
            }
        } else if (cmd->flags2 & 0x200) {
            CPnt3D *plane = ArgOfType(anim, CZAnimArg::TYPE_VEL);
            CPnt3D *arg = ArgOfType(anim, CZAnimArg::TYPE_DIR);

            if (arg) {
                CPnt3D v(arg->x, arg->y, arg->z);

                if (cmd->flags2 & 0x800)
                    v.Normalize();
                v.Scale(cmd->world_velocity.x, &v);
                if (plane)
                    v = v.Reflect(plane);
                src->SetWorldVelocity(v.x, v.y, v.z);
            }
        } else if (cmd->flags & 0x80)
            src->SetWorldVelocity(cmd->world_velocity.x, cmd->world_velocity.y, cmd->world_velocity.z);
        if (cmd->flags2 & 0x10)
            src->m_inheritVelocity = (cmd->flags2 & 0x20) != 0;
        if (cmd->flags2 & 0x80000)
            src->m_perParticleVelocity = 1;
        if (cmd->flags & 0x100)
            src->SetRange(src->m_perturbVelocityX, cmd->perturb_vel[0], cmd->perturb_vel[1]);
        if (cmd->flags & 0x200)
            src->SetRange(src->m_perturbVelocityY, cmd->perturb_vel[2], cmd->perturb_vel[3]);
        if (cmd->flags & 0x400)
            src->SetRange(src->m_perturbVelocityZ, cmd->perturb_vel[4], cmd->perturb_vel[5]);
        if (cmd->flags & 0x800)
            src->SetRange(src->m_perturbPositionX, cmd->perturb_pos[0], cmd->perturb_pos[1]);
        if (cmd->flags & 0x1000)
            src->SetRange(src->m_perturbPositionY, cmd->perturb_pos[2], cmd->perturb_pos[3]);
        if (cmd->flags & 0x2000)
            src->SetRange(src->m_perturbPositionZ, cmd->perturb_pos[4], cmd->perturb_pos[5]);
        if (cmd->flags & 0x4000) {
            float period;

            src->m_distInterval = 1;
            period = cmd->period;
            src->m_period = period;
            src->m_invPeriod = 1.0f / period;
        }
        if (cmd->flags & 0x8000) {
            float period;

            src->m_distInterval = 0;
            period = cmd->period;
            src->m_period = period;
            src->m_invPeriod = 1.0f / period;
        }
        if (cmd->flags2 & 1) {
            int n = cmd->num_periods;

            src->m_numPeriods = n;
            src->m_freezable = n == -1;
        }
        if (cmd->flags & 0x10000)
            src->m_number = cmd->number;
        if (cmd->flags & 0x20000)
            src->SetAccel(cmd->accel[0], cmd->accel[1], cmd->accel[2]);
        if (cmd->flags & 0x40000)
            src->SetFriction(cmd->friction);
        if (cmd->flags & 0x80000)
            src->SetWindFactor(cmd->wind);
        if (cmd->flags & 0x100000)
            src->SetRange(src->m_radiusRange, cmd->radius[0], cmd->radius[1]);
        if (cmd->flags & 0x200000)
            src->SetRange(src->m_initialAgeRange, cmd->initial_age[0], cmd->initial_age[1]);
        if (cmd->flags & 0x400000)
            src->SetRange(src->m_lifespanRange, cmd->lifespan[0], cmd->lifespan[1]);
        if (cmd->flags & 0x800000)
            src->SetNearFade(cmd->near_fade[0] * cmd->near_fade[0], cmd->near_fade[1] * cmd->near_fade[1]);
        if (cmd->flags & 0x1000000)
            src->SetFarFade(cmd->far_fade[0] * cmd->far_fade[0], cmd->far_fade[1] * cmd->far_fade[1]);
        if (cmd->flags2 & 0x100000)
            src->m_tint = cmd->tint;
        if (cmd->flags2 & 0x1000)
            src->m_distance = cmd->distance * cmd->distance;
        if (cmd->flags2 & 0x2000) {
            if (cmd->flags2 & 0x4000)
                src->m_landmark = 1;
            else
                src->m_landmark = 0;
        }
        if (cmd->flags2 & 0x8000) {
            if (cmd->flags2 & 0x10000)
                src->m_doAgeLOD = 1;
            else
                src->m_doAgeLOD = 0;
        }
        if (cmd->flags2 & 0x20000) {
            if (cmd->flags2 & 0x40000)
                src->m_doSpawnLOD = 1;
            else
                src->m_doSpawnLOD = 0;
        }
        if (cmd->flags & 0x40000000) {
            src->SetHasBBox(true);
            src->SetVisualDensity(cmd->visual_density);
            src->m_cloudtype = cmd->cloud_type;
        }
        if (cmd->flags & 0x2000000)
            src->SetPriority(cmd->priority);
        if ((cmd->flags & 0x4000000) || (cmd->flags & 0x8000000)) {
            zanim_particle_tex_key *key = (zanim_particle_tex_key *)((char *)cmd + cmd->tex_seq);

            if (cmd->flags & 0x4000000)
                func_0032B110(src);
            else
                src->TextureSequenceClear();
            for (int i = 0; i < cmd->num_tex; i++, key++) {
                CTexHandle *tex = anim->GetTexture(key->name);

                if (tex) {
                    if (cmd->flags & 0x4000000)
                        func_0032AAE0(src, tex);
                    else
                        src->TextureSequenceAdd(key->fraction, tex);
                }
            }
        }
        if (cmd->flags & 0x10000000) {
            float *key = (float *)((char *)cmd + cmd->color_seq);

            src->ColorSequenceClear();
            for (int i = 0; i < cmd->num_color; i++, key += 5)
                src->ColorSequenceAdd(key[0], key[1], key[2], key[3], key[4]);
        }
        if (cmd->flags & 0x80000000) {
            zdb::CModel *model = (zdb::CModel *)zdb::CWorld::GetModel(anim->GetName(cmd->model));

            src->SetModel(model);
            src->SetRange(src->m_rotationX, cmd->rotation[0], cmd->rotation[1]);
            src->SetRange(src->m_rotationY, cmd->rotation[2], cmd->rotation[3]);
            src->SetRange(src->m_rotationZ, cmd->rotation[4], cmd->rotation[5]);
        }
        if (cmd->flags & 0x20000000) {
            float *key = (float *)((char *)cmd + cmd->scale_seq);

            src->ScaleSequenceClear();
            for (int i = 0; i < cmd->num_scale; i++, key += 2)
                src->ScaleSequenceAdd(key[0], key[1]);
        }
    }
    return true;
}

/* a surface's reaction in the record's list (SOCOM 1's, a word with SOCOM II's extra bits): the material
 * it answers, the sound and the sequence to start, the sound's fade distance and the bounce */
struct zanim_motion_surface {
    unsigned int has_fade : 1;
    unsigned int has_bounce : 1;
    unsigned int material : 8;
    unsigned int sound : 8;
    unsigned int seq : 8;
    unsigned int _bits : 6;
    float fade;                     /* 0x4 */
    float bounce;                   /* 0x8 */
};

/* the lowest walkable ground of the altitudes under a point (inline: SOCOM 1 called GetAltitude) */
static inline zdb::IntersectStruct *LowestGround(zdb::DiIntersect *di)
{
    zdb::IntersectStruct *best = 0;
    float *y = 0;
    int i;
    int n = di->m_Cnt;

    for (i = 0; i < n; i++) {
        zdb::IntersectStruct *is = &di->m_Intersects[i];

        if (is && is->m_node && !(is->m_node->m_socom2_a1 & 4)) {
            if (!y) {
                y = &is->m_pos.y;
                best = is;
            } else if (is->m_pos.y < *y) {
                y = &is->m_pos.y;
                best = is;
            }
        }
    }
    return best;
}

/* the object of the tick's first call: an inline with a body is evaluated ahead of the plain arguments,
 * so a0 is loaded ahead of the node index and the index reads cmd's saved register, not a0 -- a stand-in,
 * the original's spelling unknown (SOCOM 1's prologue reads the same) */
static inline CZAnim *TickAnim(CZAnim *a)
{
    CZAnim *r = a;

    return r;
}

/* OBJECT_MOTION's tick: the node flown one step, ground (flag 0x40) and walls (0x80) bouncing it
 * through the surfaces' list, a sound and a sequence at the first bounce; then its velocity, spin
 * (0x100), roll from its travel (0x200, 0x400) and scale (0x10000) stepped (SOCOM 1's; the walk over
 * the altitudes and the characters' flag SOCOM II's) */
bool zAnimObjectMotionTick(_zanim_cmd_hdr *hdr, float *dT)
{
    CZAnim *anim = ZAnim.m_CurAnim;
    zanim_cmd_motion *cmd = (zanim_cmd_motion *)hdr;
    CPnt3D delta(0.0f, 0.0f, 0.0f);
    CNode *node = TickAnim(anim)->GetNode(cmd->node, false);
    bool done;
    float step;

    if (!node)
        return true;
    if ((cmd->flags & 1) && !(*dT + ZAnim.m_CurSeq->cmd_timer <= cmd->time)) {
        step = cmd->time - ZAnim.m_CurSeq->cmd_timer;
        done = true;
        *dT -= step;
    } else {
        done = false;
        step = *dT;
        *dT = 0.0f;
    }

    float left;
    float velStep = step;

    left = step;

    if ((cmd->flags & 8) || (cmd->flags & 0x10) || (cmd->flags & 0x800)) {
        CPnt3D pos(0.0f, 0.0f, 0.0f);
        CPnt3D to;
        bool hitGround = false;
        bool hitWall = false;
        const CBBox *box = node->GetBBox();
        CPnt3D ext;
        CPnt3D size;
        float speed;
        float probe;
        float half;

        box->m_max.Sub(&box->m_min, &ext);
        TransformVectors(&node->m_matrix, &ext, &size, 1);
        half = fabsf(size.y);
        probe = half * cmd->probe;
        half = half * 0.5f;
        delta = cmd->cur_vel * left;

        zanim_motion_surface *surfA = 0;

        pos.x = node->m_matrix.m_matrix[3][0];
        pos.y = node->m_matrix.m_matrix[3][1];
        pos.z = node->m_matrix.m_matrix[3][2];

        zanim_motion_surface *surfB = 0;

        if ((cmd->flags & 0x40) || (cmd->flags & 0x80)) {
            bool characters = (cmd->flags & 0x40000) ? true : false;

            while (left > 0.01f) {
                bool moved = false;
                bool stop = false;
                bool steep = false;
                float xz = delta.x * delta.x + delta.z * delta.z;

                if (cmd->flags & 0x80) {
                    if (delta.y >= 0.0f || xz > delta.y * delta.y || xz > 0.1f)
                        steep = true;
                }
                if ((cmd->flags & 0x40) && cmd->cur_vel.y < 0.0f && !steep) {
                    CPnt3D p(pos.x, pos.y, pos.z);
                    zdb::IntersectStruct *hit;

                    moved = true;
                    bool was = node->m_active;

                    node->SetActive(false);
                    hit = ftsGetAltitudeApprox(&p, half, false);
                    if (!hit) {
                        CPnt3D q(p.x, p.y + 100.0f, p.z);

                        hit = LowestGround(zdb::CWorld::m_world->GetAltitudes(&q));
                    }
                    node->SetActive(was);

                    CMaterialEx *ex = 0;

                    if (hit)
                        ex = CMaterialExArray::GetMaterialEx(hit->GetMaterial());
                    if (ex && !ex->GetLiquid()) {
                        hit->m_pos.y += probe;
                        if (pos.y < hit->m_pos.y - probe) {
                            done = true;
                            left = 0.0f;
                            pos.x = hit->m_pos.x;
                            pos.y = hit->m_pos.y;
                            pos.z = hit->m_pos.z;
                            delta = CPnt3D::zero;
                        } else if (hit->m_pos.y >= pos.y + delta.y) {
                            hitGround = true;
                            speed = cmd->cur_vel.Length();
                            if (cmd->surfaces > 0) {
                                zanim_motion_surface *surf = (zanim_motion_surface *)((char *)cmd + cmd->surfaces);

                                for (int i = 0; i < cmd->surf_count; surf++, i++) {
                                    if (surf->material == hit->GetMaterial()) {
                                        surfA = surf;
                                        break;
                                    }
                                }
                            }

                            CPnt3D n;

                            cmd->cur_vel.Normalize(&n);

                            float cosine = fabsf(n.x * hit->m_norm.x + n.y * hit->m_norm.y + n.z * hit->m_norm.z);

                            left *= 1.0f - (hit->m_pos.y - pos.y) / delta.y;
                            cmd->cur_vel = cmd->cur_vel.Reflect(&hit->m_norm);

                            float bounce;

                            if (surfA && surfA->has_bounce)
                                bounce = surfA->bounce;
                            else
                                bounce = cmd->bounce;

                            if (bounce < 1.0f) {
                                bounce = (1.0f - bounce) * cosine;
                                cmd->cur_vel.Scale(1.0f - bounce, &cmd->cur_vel);
                            } else
                                cmd->cur_vel.Scale(bounce, &cmd->cur_vel);
                            pos.x = hit->m_pos.x;
                            pos.y = hit->m_pos.y;
                            pos.z = hit->m_pos.z;
                            if (cmd->cur_vel.Length() < 0.08f * cmd->cur_acc.Length()) {
                                done = true;
                                delta = CPnt3D::zero;
                            } else {
                                delta = cmd->cur_vel * left;
                                velStep = left;
                                cmd->cur_acc.y = cmd->gravity * CurSetGravity();
                            }
                        } else {
                            stop = true;
                            left = 0.0f;
                        }
                    } else {
                        stop = true;
                        left = 0.0f;
                    }
                }
                if (!done && ((cmd->flags & 0x80) || steep) && !stop) {
                    moved = true;
                    to = pos + delta;

                    bool was = node->m_active;

                    node->SetActive(false);

                    zdb::IntersectStruct *hit = zdb::CWorld::m_world->GetIntersect(&pos, &to, characters);

                    node->SetActive(was);

                    CMaterialEx *ex = 0;

                    if (hit)
                        ex = CMaterialExArray::GetMaterialEx(hit->GetMaterial());
                    if (ex && !ex->GetLiquid()) {
                        float y0 = cmd->cur_vel.y;

                        hitWall = true;
                        if (cmd->surfaces > 0) {
                            zanim_motion_surface *surf = (zanim_motion_surface *)((char *)cmd + cmd->surfaces);

                            for (int i = 0; i < cmd->surf_count; surf++, i++) {
                                if (surf->material == hit->GetMaterial()) {
                                    surfB = surf;
                                    break;
                                }
                            }
                        }
                        if (cmd->flags & 0x20)
                            speed = cmd->cur_vel.Length();
                        cmd->cur_vel = cmd->cur_vel.Reflect(&hit->m_norm);

                        float bounce;

                        if (surfB && surfB->has_bounce)
                            bounce = surfB->bounce;
                        else
                            bounce = cmd->bounce;
                        cmd->cur_vel.Scale(bounce, &cmd->cur_vel);

                        CPnt3D toHit = hit->m_pos - pos;

                        left *= 1.0f - toHit.Length() / delta.Length();

                        float t = 1.0f - half / toHit.Length();

                        if (t > 1.0f)
                            t = 1.0f;
                        pos += toHit * t;
                        float lenAcc = cmd->cur_acc.Length();
                        float lenVel = cmd->cur_vel.Length();

                        if (hit->m_norm.y > 0.3f && y0 <= 0.0f && lenVel < 0.08f * lenAcc) {
                            done = true;
                            delta = CPnt3D::zero;
                        } else {
                            delta = cmd->cur_vel * left;
                            if (hit->m_norm.y > 0.3f) {
                                velStep = left;
                                cmd->cur_acc.y = cmd->gravity * CurSetGravity();
                            }
                        }
                    } else
                        left = 0.0f;
                }
                if (!moved)
                    left = 0.0f;
            }
        }
        to = pos + delta;
        node->SetPosition(to.x, to.y, to.z);
        if (hitGround || hitWall) {
            zanim_motion_surface *surf = 0;

            if (surfA)
                surf = surfA;
            else if (surfB)
                surf = surfB;
            if (surf && surf->seq != 0)
                ZAnim.ActivateSequence(anim->GetName(surf->seq));
            else if (cmd->seq != 0)
                ZAnim.ActivateSequence(anim->GetName(cmd->seq));
            if (cmd->flags & 0x20) {
                _zanim_sound *snd = 0;

                if (surf && surf->sound != 0)
                    snd = anim->GetSoundRef(surf->sound);
                else if (cmd->sound != 0)
                    snd = anim->GetSoundRef(cmd->sound);
                if (snd) {
                    float vol = 1.0f;
                    float fade;

                    if (surf && surf->has_fade)
                        fade = surf->fade;
                    else
                        fade = cmd->fade;

                    if (!(fade < 0.0f) && speed < fade)
                        vol = speed / fade;
                    snd->sound_handle->PlaySound3D(&to, true, vol, 0, 0, 255);
                }
            }
        }
        if ((cmd->flags & 2) && cmd->cur_vel.y < 0.0f) {
            float e = cmd->cur_vel.y * cmd->_14;

            e = ZAnim.InvExp(e);
            cmd->cur_vel.y += step * (cmd->cur_acc.y * e);
            cmd->cur_vel.x += cmd->cur_acc.x * step;
            cmd->cur_vel.z += cmd->cur_acc.z * step;
        } else
            cmd->cur_vel += cmd->cur_acc * velStep;
    }
    if (cmd->flags & 0x100) {
        CPnt3D *v = (CPnt3D *)((char *)cmd + cmd->spin);
        CPnt3D r = v[2] * step;
        CQuat cur;
        CQuat d;
        CQuat q;

        node->GetRotation(&cur);
        d.MakeYXZRot(r.y, r.x, r.z);
        cur.Mul(&d, &q);
        q.Normalize();
        node->SetRotation(q);
        v[2] += v[1] * step;
    }
    if (cmd->flags & 0x200) {
        float *a = (float *)((char *)cmd + cmd->alpha);
        CPnt3D r;

        r.x = a[2] * delta.z;
        r.y = 0.0f;
        r.z = -(a[2] * delta.x);
        cmd->rot.Add(&r, &cmd->rot);
        node->SetRotation(&cmd->rot);
    }
    if (cmd->flags & 0x400) {
        float *a = (float *)((char *)cmd + cmd->alpha);
        CPnt3D d(cmd->cur_vel);

        d.Normalize();

        CPnt3D r;

        r.x = step * (a[2] * d.z);
        r.y = 0.0f;
        r.z = -(step * (a[2] * d.x));
        cmd->rot.Add(&r, &cmd->rot);
        node->SetRotation(&cmd->rot);
        a[2] += a[1] * step;
    }
    if (cmd->flags & 0x10000) {
        CPnt3D *v = (CPnt3D *)((char *)cmd + cmd->scale);
        CPnt3D sc;

        node->GetScale(&sc);
        sc += v[2] * step;
        node->SetScale(&sc);
        v[2] += v[1] * step;
    }
    return done;
}

/* move a node: to a point (flag 1), by it from where the node is (flag 4), and by the anim's
 * call argument (flag 2), in another node's frame if there is one; flags 8, 0x10 and 0x20 keep
 * the node's own x, y and z */
struct zanim_cmd_transstate {
    _zanim_cmd_hdr hdr;
    unsigned short flags;
    unsigned char node;
    unsigned char ref;
    CPnt3D pos;
};

bool zAnimObjectTranslateStateTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_transstate *cmd = (zanim_cmd_transstate *)hdr;
    CNode *node;
    CNode *ref;
    bool moved;
    CZAnim *anim = ZAnim.m_CurAnim;

    node = anim->GetNode(cmd->node, false);
    ref = anim->GetNode(cmd->ref, false);
    if (node) {
        CPnt3D pos(0.0f, 0.0f, 0.0f);
        moved = false;

        if (cmd->flags & 4) {
            pos.x = node->m_matrix.m_matrix[3][0];
            pos.y = node->m_matrix.m_matrix[3][1];
            pos.z = node->m_matrix.m_matrix[3][2];
            pos.Add(&cmd->pos, &pos);
            moved = true;
        } else if (cmd->flags & 1) {
            pos.Add(&cmd->pos, &pos);
            moved = true;
        }
        if (cmd->flags & 2) {
            CPnt3D *arg = anim->GetArgPnt3D();

            if (arg) {
                pos = pos + *arg;
                moved = true;
            }
        }
        if (moved || ref) {
            if (ref)
                ref->TransformToWorld(pos);
            CPnt3D cur = node->GetPosition();

            if (!(cmd->flags & 8))
                cur.x = pos.x;
            if (!(cmd->flags & 0x10))
                cur.y = pos.y;
            if (!(cmd->flags & 0x20))
                cur.z = pos.z;
            node->SetPosition(cur.x, cur.y, cur.z);
        }
    }
    return true;
}

/* set (flag 1) or add to (flag 2) a node's rotation, after giving it another node's matrix
 * -- that node's own (flag 4) or its world one -- and keep it where it was */
struct zanim_cmd_rotstate {
    _zanim_cmd_hdr hdr;
    unsigned short flags;
    unsigned char node;
    unsigned char ref;
    CPnt3D rot;
};

bool zAnimObjectRotateStateTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_rotstate *cmd = (zanim_cmd_rotstate *)hdr;
    CZAnim *anim = ZAnim.m_CurAnim;
    CNode *node = anim->GetNode(cmd->node, false);
    CNode *ref = anim->GetNode(cmd->ref, false);

    if (node) {
        CPnt3D rot(0.0f, 0.0f, 0.0f);
        float x = node->m_matrix.m_matrix[3][0];
        float y = node->m_matrix.m_matrix[3][1];
        float z = node->m_matrix.m_matrix[3][2];

        if (ref) {
            if (cmd->flags & 4)
                node->SetMatrix(&ref->m_matrix);
            else {
                CMatrix m;

                ref->BuildMTW(m);
                node->SetMatrix(&m);
            }
        }
        if (cmd->flags & 1) {
            rot.Add(&cmd->rot, &rot);
            node->SetRotation(&rot);
        }
        if (cmd->flags & 2) {
            node->GetRotation(&rot);
            rot.Add(&cmd->rot, &rot);
            node->SetRotation(&rot);
        }
        node->SetPosition(x, y, z);
    }
    return true;
}

/* a node of the current anim */
struct zanim_cmd_node {
    _zanim_cmd_hdr hdr;
    unsigned char node;
};

/* OBJECT_MAKE_WORLDCHILD (new in SOCOM II): move a node of the current anim to the world's
 * root, keeping where it is in the world */
extern "C" bool func_00263B30(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_node *cmd = (zanim_cmd_node *)hdr;
    CNode *node = ZAnim.m_CurAnim->GetNode(cmd->node, false);

    if (node) {
        CNode *parent = node->m_parent;

        if (parent != zdb::CWorld::m_world) {
            CMatrix m;

            node->BuildMTW(m);
            if (parent)
                parent->DeleteChild(node);
            zdb::CWorld::m_world->AddChild(node);
            node->SetMatrix(&m);
        }
    }
    return true;
}

/* TIMER: the anims' shared timer against a value -- ==, !=, >=, <=, >, < -- or set it (6) */
struct zanim_cmd_timer {
    _zanim_cmd_hdr hdr;
    unsigned char op;
    unsigned char pad[3];
    float value;
};

class CMission;
extern CMission theMission;
/* Z_PORT: through the host object; the PS2 build keeps the placeholders apart, as MW shares one %hi between accesses to one symbol */
#if Z_PORT
#define data_004365C8 (*(float *)((char *)&::theMission + 0xE8))   /* theMission+0xE8 */
#else
extern float data_004365C8;
#endif

bool zAnimTimerTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_timer *cmd = (zanim_cmd_timer *)hdr;
    float timer = data_004365C8;

    switch (cmd->op) {
    case 6:
        data_004365C8 = cmd->value;
        return true;
    case 0:
        if (timer == cmd->value)
            return true;
        return false;
    case 1:
        if (timer != cmd->value)
            return true;
        return false;
    case 2:
        if (timer >= cmd->value)
            return true;
        return false;
    case 3:
        if (timer <= cmd->value)
            return true;
        return false;
    case 4:
        if (timer > cmd->value)
            return true;
        return false;
    case 5:
        if (timer < cmd->value)
            return true;
        return false;
    }
    return true;
}

/* DESTRUCTOR: break a node of the current anim apart through the particle system's
 * destruction manager, under the name of one of the anim's names */
struct zanim_cmd_destructor {
    _zanim_cmd_hdr hdr;
    unsigned char node;
    unsigned char name;
    unsigned char count;
    unsigned char pad;
    PNT4D color;                    /* (CPnt4D's 16-byte alignment would put it at +0x10) */
    float scale;
    float range[3][2];              /* per axis, low and high */
    CPnt3D spin;
    CPnt3D velocity;
    float life;
};

namespace Particle {
void DestructionManager(zdb::CNode *node, char *name, CPnt4D *color, float scale, CPnt3D *lo,
                        CPnt3D *hi, CPnt3D *spin, CPnt3D *velocity, int count, float life);
}

bool zAnimDestructorTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_destructor *cmd = (zanim_cmd_destructor *)hdr;
    CZAnim *anim = ZAnim.m_CurAnim;
    CPnt3D lo(cmd->range[0][0], cmd->range[1][0], cmd->range[2][0]);
    CPnt3D hi(cmd->range[0][1], cmd->range[1][1], cmd->range[2][1]);
    CPnt3D spin(cmd->spin.x, cmd->spin.y, cmd->spin.z);
    CPnt3D velocity(cmd->velocity.x, cmd->velocity.y, cmd->velocity.z);
    char name[144];                 /* (129 to 144 all fit the frame) */

    sprintf(name, "%s", anim->GetName(cmd->name));
    Particle::DestructionManager(anim->GetNode(cmd->node, false), name, (CPnt4D *)&cmd->color, cmd->scale,
                                 &lo, &hi, &spin, &velocity, cmd->count, cmd->life);
    return true;
}

/* the node's light level, a signed byte at 0xA0: SOCOM II's, past SOCOM 1's layout */
static inline signed char &NodeLight(zdb::CNode *node)
{
    return ((signed char *)node)[Z_OFS(0xA0, 0xAC)];   /* (Z_PORT: CNode's m_socom2_a0 at 0xac on the host) */
}

/* a value curve: (time, value) keys */
struct zanim_key {
    float t;
    float v;
};

/* UPDATE_SHADOW_MAP_LIGHTING: a node's two shadow-map switches (flags 1/2 and 4/8; the node's
 * functions not named yet) and its light level -- set (0x10), taken from the AI map at the node
 * (0x20), or read off a curve over the command's time. OPEN, 5 instructions: the curve's key
 * count and count - 1 take each other's registers (a0/v1); an int count, a `last` local before
 * or after it, and other declaration orders are all further off. */
struct zanim_cmd_shadowlight {
    _zanim_cmd_hdr hdr;
    unsigned char flags;
    unsigned char level;
    unsigned short node;
    unsigned short count;
    unsigned short keys;            /* the curve's offset from the record */
    float time;
};

/* the AI maps (ai_maps.h's CAiMaps: only the two lookups the light tick makes; the location a word on
 * the tick's stack, ai.h's CAiMapLoc) */
class CAiMapLoc;
class CAiMaps {
public:
#if Z_PORT   /* the definition's narrow return: on the host the callee sets only AL/AX (tools/retcheck.py) */
    bool GetLocation(const CPnt3D *p, CAiMapLoc &loc);                           /* 0x52DC70 */
#else
    int GetLocation(const CPnt3D *p, CAiMapLoc &loc);                           /* 0x52DC70 */
#endif
    float GetInterpolatedShadow(const CAiMapLoc &loc, const CPnt3D *p, bool b);   /* 0x52CE10 */
};
extern CAiMaps AiMaps;
extern const float data_003DD018;
extern const float data_003DD020;
/* CAMERA: the world camera's view, clip planes and fog colour, each moved from a start to an
 * end over the command's time (a rate per second) -- per parameter two flag bits, 2 moved and 1
 * the start given (else taken from the camera), then 0x10000/0x20000 the fog on/off */
struct zanim_cmd_camera_param {
    float start;
    float end;
    float rate;
};

struct zanim_cmd_camera {
    _zanim_cmd_hdr hdr;
    unsigned int flags : 24;
    unsigned int node : 8;
    zanim_cmd_camera_param hfov;        /* 0x8: half angles, radians */
    zanim_cmd_camera_param vfov;        /* 0x14 */
    zanim_cmd_camera_param near_plane;  /* 0x20 */
    zanim_cmd_camera_param mid_plane;   /* 0x2C */
    zanim_cmd_camera_param far_plane;   /* 0x38 */
    zanim_cmd_camera_param fog_near;    /* 0x44 */
    zanim_cmd_camera_param fog_far;     /* 0x50 */
    zanim_cmd_camera_param fog_color[3];    /* 0x5C: red, green, blue */
    float time;                         /* 0x80 */
};

void zAnimCameraBegin(_zanim_cmd_hdr *hdr)
{
    zanim_cmd_camera *cmd = (zanim_cmd_camera *)hdr;
    zdb::CCamera *cam = (zdb::CCamera *)ZAnim.m_CurAnim->GetNode(cmd->node, false);

    if (!cam)
        return;
    if (cmd->flags & 2) {
        if (cmd->flags & 1)
            cam->SetHalfHorizontalFOVRadians(cmd->hfov.start, true);
        else
            cmd->hfov.start = cam->m_hfov;
        if (!(cmd->flags & 1))
            cmd->hfov.rate = (1.0f / cmd->time) * (cmd->hfov.end - cmd->hfov.start);
    }
    if (cmd->flags & 8) {
        if (cmd->flags & 4)
            cam->SetHalfVerticalFOVRadians(cmd->vfov.start, true);
        else
            cmd->vfov.start = cam->m_vfov;
        if (!(cmd->flags & 4))
            cmd->vfov.rate = (1.0f / cmd->time) * (cmd->vfov.end - cmd->vfov.start);
    }
    if (cmd->flags & 0x20) {
        if (cmd->flags & 0x10)
            cam->SetNearClip(cmd->near_plane.start);
        else
            cmd->near_plane.start = cam->m_near_plane;
        if (!(cmd->flags & 0x10))
            cmd->near_plane.rate = (1.0f / cmd->time) * (cmd->near_plane.end - cmd->near_plane.start);
    }
    if (cmd->flags & 0x80) {
        if (cmd->flags & 0x40)
            cam->SetMidClip(cmd->mid_plane.start);
        else
            cmd->mid_plane.start = cam->m_mid_plane;
        if (!(cmd->flags & 0x40))
            cmd->mid_plane.rate = (1.0f / cmd->time) * (cmd->mid_plane.end - cmd->mid_plane.start);
    }
    if (cmd->flags & 0x200) {
        if (cmd->flags & 0x100)
            cam->SetFarClip(cmd->far_plane.start);
        else
            cmd->far_plane.start = cam->m_far_plane;
        if (!(cmd->flags & 0x100))
            cmd->far_plane.rate = (1.0f / cmd->time) * (cmd->far_plane.end - cmd->far_plane.start);
    }
    if (cmd->flags & 0x800) {
        if (cmd->flags & 0x400)
            cam->m_fog_near = cmd->fog_near.start;
        else
            cmd->fog_near.start = cam->m_fog_near;
        if (!(cmd->flags & 0x400))
            cmd->fog_near.rate = (1.0f / cmd->time) * (cmd->fog_near.end - cmd->fog_near.start);
    }
    if (cmd->flags & 0x2000) {
        if (cmd->flags & 0x1000)
            cam->m_fog_far = cmd->fog_far.start;
        else
            cmd->fog_far.start = cam->m_fog_far;
        if (!(cmd->flags & 0x1000))
            cmd->fog_far.rate = (1.0f / cmd->time) * (cmd->fog_far.end - cmd->fog_far.start);
    }
    if (cmd->flags & 0x8000) {
        if (cmd->flags & 0x4000)
            cam->m_fog_color = CPnt4D(cmd->fog_color[0].start, cmd->fog_color[1].start,
                                      cmd->fog_color[2].start, 0.0f);
        else {
            CPnt4D c = cam->GetFogColor();

            cmd->fog_color[0].start = c.x;
            cmd->fog_color[1].start = c.y;
            cmd->fog_color[2].start = c.z;
        }
        if (!(cmd->flags & 0x4000)) {
            float inv = 1.0f / cmd->time;

            cmd->fog_color[0].rate = inv * (cmd->fog_color[0].end - cmd->fog_color[0].start);
            cmd->fog_color[1].rate = inv * (cmd->fog_color[1].end - cmd->fog_color[1].start);
            cmd->fog_color[2].rate = inv * (cmd->fog_color[2].end - cmd->fog_color[2].start);
        }
    }
    if (cmd->flags & 0x10000)
        cam->m_fog_enabled = true;
    if (cmd->flags & 0x20000)
        cam->m_fog_enabled = false;
}

/* a value moved at a rate for a time (the CAMERA tick's step, each parameter's value in a
 * register of its own; the name is ours) */
static inline float zAnimStep(float v, float rate, float step)
{
    v += rate * step;
    return v;
}

bool zAnimCameraTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_camera *cmd = (zanim_cmd_camera *)hdr;
    zdb::CCamera *cam = (zdb::CCamera *)ZAnim.m_CurAnim->GetNode(cmd->node, false);
    bool done;

    if (!cam)
        return true;
    float step = *dT;
    float t = ZAnim.m_CurSeq->cmd_timer;
    if (!(step + t <= cmd->time)) {
        done = true;
        step = cmd->time - t;
        *dT -= step;
    } else {
        *dT = 0.0f;
        done = false;
    }
    if (done) {
        if (cmd->flags & 2)
            cam->SetHalfHorizontalFOVRadians(cmd->hfov.end, true);
        if (cmd->flags & 8)
            cam->SetHalfVerticalFOVRadians(cmd->vfov.end, true);
        if (cmd->flags & 0x20)
            cam->SetNearClip(cmd->near_plane.end);
        if (cmd->flags & 0x80)
            cam->SetMidClip(cmd->mid_plane.end);
        if (cmd->flags & 0x200)
            cam->SetFarClip(cmd->far_plane.end);
        if (cmd->flags & 0x800)
            cam->m_fog_near = cmd->fog_near.end;
        if (cmd->flags & 0x2000)
            cam->m_fog_far = cmd->fog_far.end;
        if (cmd->flags & 0x8000)
            cam->m_fog_color = CPnt4D(cmd->fog_color[0].end, cmd->fog_color[1].end, cmd->fog_color[2].end,
                                      0.0f);
    } else {
        if (cmd->flags & 2)
            cam->SetHalfHorizontalFOVRadians(zAnimStep(cam->m_hfov, cmd->hfov.rate, step), true);
        if (cmd->flags & 8)
            cam->SetHalfVerticalFOVRadians(zAnimStep(cam->m_vfov, cmd->vfov.rate, step), true);
        if (cmd->flags & 0x20)
            cam->SetNearClip(zAnimStep(cam->m_near_plane, cmd->near_plane.rate, step));
        if (cmd->flags & 0x80)
            cam->SetMidClip(zAnimStep(cam->m_mid_plane, cmd->mid_plane.rate, step));
        if (cmd->flags & 0x200)
            cam->SetFarClip(zAnimStep(cam->m_far_plane, cmd->far_plane.rate, step));
        if (cmd->flags & 0x800)
            cam->m_fog_near = zAnimStep(cam->m_fog_near, cmd->fog_near.rate, step);
        if (cmd->flags & 0x2000)
            cam->m_fog_far = zAnimStep(cam->m_fog_far, cmd->fog_far.rate, step);
        if (cmd->flags & 0x8000) {
            CPnt4D c = cam->GetFogColor();

            c.x += cmd->fog_color[0].rate * step;
            c.y += cmd->fog_color[1].rate * step;
            c.z += cmd->fog_color[2].rate * step;
            cam->m_fog_color = CPnt4D(c.x, c.y, c.z, 0.0f);
        }
    }
    return done;
}

/* SOCOM II's: a sound played through a streamer of its own, a global's (not named yet) */
extern "C" void func_003428F0(CSnd *sound, int vol, int a, float b, float c);

/* SOUND: start one of the anim's sounds (flag 0x80) -- at a volume (0x10), pan (0x20) and pitch
 * (0x40), placed (4 an offset, 8 the anim's argument point, 2 a node's origin) or not, or as
 * music (0x400, 0x800) -- or change the one playing; stop it (0x100: faded out when the sound
 * has a fade time); 0x200 stops it when the anim exits. Flag 1 looks up a node and drops it,
 * as the code does. */
struct zanim_cmd_sound {
    _zanim_cmd_hdr hdr;
    unsigned short flags;           /* 0x4 */
    unsigned char sound;            /* 0x6 */
    unsigned char node;             /* 0x7 */
    float vol;                      /* 0x8 */
    unsigned short pan;             /* 0xC */
    unsigned short pitch;           /* 0xE */
    unsigned char pos_node;         /* 0x10 */
    unsigned char _11;
    short fade_off;                 /* 0x12: the fade time's, from the record */
    CPnt3D offset;                  /* 0x14 */
};

bool zAnimSoundTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_sound *cmd = (zanim_cmd_sound *)hdr;
    bool placed = false;
    _zanim_sound *snd = 0;
    int pan;
    int pitch;
    CZAnim *anim = ZAnim.m_CurAnim;
    CPnt3D pos(0.0f, 0.0f, 0.0f);

    if (cmd->flags & 1)
        anim->GetNode(cmd->node, false);
    else
        snd = anim->GetSoundRef(cmd->sound);
    if (snd && cmd->fade_off > 0)
        snd->fade = *(float *)((char *)cmd + cmd->fade_off);
    if ((cmd->flags & 0x200) && snd)
        snd->stop_on_exit = 1;
    if (cmd->flags & 0x80) {
        float vol = 1.0f;

        pan = -1;
        pitch = 0;
        if (cmd->flags & 0x10)
            vol = cmd->vol;
        if (cmd->flags & 0x20)
            pan = cmd->pan;
        if (cmd->flags & 0x40)
            pitch = cmd->pitch;
        if (cmd->flags & 4) {
            placed = true;
            pos.Add(&cmd->offset, &pos);
        }
        if (cmd->flags & 8) {
            CPnt3D *arg = anim->GetArgPnt3D();

            if (arg) {
                placed = true;
                pos = pos + *arg;
            }
        }
        if (cmd->flags & 2) {
            CNode *node = anim->GetNode(cmd->pos_node, false);

            if (node) {
                placed = true;
                node->TransformToWorld(pos);
            }
        }
        if (snd && snd->sound_instance) {
            snd->sound_instance->Stop();
            CSndInstance::ReleaseSoundInstance(snd->sound_instance);
            snd->sound_instance = 0;
        }
        if ((cmd->flags & 0x400) || (cmd->flags & 0x800)) {
            if (snd) {
                if (cmd->flags & 0x400)
                    CSndJukebox::Play((MUSIC_MODE)1, snd->sound_handle);
                else if (cmd->flags & 0x800)
                    CSndJukebox::Play((MUSIC_MODE)3, snd->sound_handle);
            }
        } else if (placed) {
            if (snd)
                snd->sound_instance = snd->sound_handle->PlaySound3D(&pos, vol, pitch, 0, 255);
        } else if (snd) {
            CSnd *sound = snd->sound_handle;

            if (sound->m_socom2_bit4 || sound->m_socom2_bit5) {
                func_003428F0(sound, 255, 0, 30.0f, 1.0f);
                snd->sound_instance = 0;
            } else
                snd->sound_instance = sound->PlaySoundVolPanPitch(vol, pan, pitch, 0, 255);
        }
    } else if (snd && snd->sound_instance) {
        if (cmd->flags & 0x10)
            snd->sound_instance->SetVol(cmd->vol);
        if (cmd->flags & 0x20)
            snd->sound_instance->SetPan(cmd->pan);
        if (cmd->flags & 0x40)
            snd->sound_instance->SetPitch(cmd->pitch);
        if (cmd->flags & 4) {
            placed = true;
            pos.Add(&cmd->offset, &pos);
        }
        if (cmd->flags & 8) {
            CPnt3D *arg = anim->GetArgPnt3D();

            if (arg) {
                placed = true;
                pos = pos + *arg;
            }
        }
        if (cmd->flags & 2) {
            CNode *node = anim->GetNode(cmd->pos_node, false);

            if (node) {
                placed = true;
                node->TransformToWorld(pos);
            }
        }
        if (placed)
            snd->sound_instance->SetPos(&pos);
    }
    if (cmd->flags & 0x100) {
        if (snd && snd->sound_instance) {
            if (snd->fade > 0.0f) {
                snd->sound_instance->FadeOut(snd->fade);
                snd->sound_instance->TerminateOnFinish();
            } else {
                snd->sound_instance->Stop();
                CSndInstance::ReleaseSoundInstance(snd->sound_instance);
            }
            snd->sound_instance = 0;
        } else if (snd && snd->sound_handle && snd->sound_handle->m_socom2_bit3) {
            Headset *manager = Headset::ftsGetHeadset();

            if (manager)
                manager->StopSound(0, snd->sound_handle);
        }
    }
    return true;
}


/* the light's clamp is zmath.h's _saturate<float>, whose instance (0x267A60) this unit links. The
 * key count is read off the command at each use (one CSE temporary, coloured ahead of n - 1: the
 * count in a0, n - 1 in v1); a named `n` local is coloured first and swaps the pair */

extern "C" bool func_002656F0(_zanim_cmd_hdr *hdr, float *dT)
{
    bool done = true;
    zanim_cmd_shadowlight *cmd = (zanim_cmd_shadowlight *)hdr;
    CNode *node = ZAnim.m_CurAnim->GetNode(cmd->node, false);

    if (node) {
        if (cmd->flags & 1) {
            if (cmd->flags & 2)
                node->SetDynamicMotion(true, true);
            else
                node->SetDynamicMotion(false, true);
        }
        if (cmd->flags & 4) {
            if (cmd->flags & 8)
                node->SetDynamicLight(true, true);
            else
                node->SetDynamicLight(false, true);
        }
        if (cmd->flags & 0x10)
            NodeLight(node) = 127 - cmd->level;
        if (cmd->flags & 0x20) {
            CPnt3D p(0.0f, 0.0f, 0.0f);
            int cell;

            node->m_matrix.Transform(&p, 1);
            if (AiMaps.GetLocation(&p, *(CAiMapLoc *)&cell)) {
                float light = AiMaps.GetInterpolatedShadow(*(CAiMapLoc *)&cell, &p, false);

                _saturate(&light, data_003DD018, data_003DD020);
                NodeLight(node) = (int)(127.0f * (1.0f - light));
            }
        }
        if (cmd->keys > 0) {
            zanim_key *key = (zanim_key *)((char *)cmd + cmd->keys);
            float v = 0.0f;
            float t = *dT + ZAnim.m_CurSeq->cmd_timer;

            if (!(t <= key[0].t)) {
                bool found;
                int i;

                found = false;
                for (i = 0; i < cmd->count - 1; i++) {
                    bool in = t <= key[i + 1].t;

                    if (in) {
                        found = true;
                        v = key[i].v + (t - key[i].t) / (key[i + 1].t - key[i].t) * (key[i + 1].v - key[i].v);
                        break;
                    }
                }
                if (!found)
                    v = key[cmd->count - 1].v;
            }
            NodeLight(node) = 127 - (int)v;
        }
    }
    float time = cmd->time;

    if (!(time <= 0.0f)) {
        float t = ZAnim.m_CurSeq->cmd_timer;
        float step = *dT;

        if (!(step + t <= time)) {
            done = true;
            *dT -= time - t;
        } else {
            done = false;
            *dT = 0.0f;
        }
    }
    return done;
}

/* MESSAGE: put up a message -- string `text` of the game's text table, or else the anim's name
 * number `name` -- for `time` seconds, on theMission's message queue (0x4366A0, theMission +
 * 0x6A0) through C2DMessage_Q::Add_Message 0x2B6530 (SOCOM 1's, grown: the game states' round 51
 * named the row) -- the kind 0, the byte at +11 passed as its bool unconverted (an lbu straight
 * into a3: a bool field), 0 for its int, the time as its float */
struct zanim_cmd_message {
    _zanim_cmd_hdr hdr;
    unsigned short name;
    unsigned short text;
    unsigned char pad[3];
    bool centered;
    float time;
};

/* fts_state.h's message kind and fts_message.cpp's queue (only its line add), as the game
 * states' units declare them */
enum MSGTYPE {
    MSGTYPE_PLAYER = 0,
    MSGTYPE_SYSTEM = 1,
    MSGTYPE_ALERT = 5
};

class C2DMessage_Q {
public:
    void Add_Message(const char *text, MSGTYPE type, bool centered, int time, float scale);
};

/* Z_PORT: through the host object; the PS2 build keeps the placeholders apart, as MW shares one %hi between accesses to one symbol */
#if Z_PORT
#define data_004366A0 (*(char (*)[])((char *)&::theMission + 0x1C0))   /* theMission+0x1C0 */
#else
extern char data_004366A0[];
#endif
const char *GetString(int id);   /* 0x361B40 */

bool zAnimMessageTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_message *cmd = (zanim_cmd_message *)hdr;
    CZAnim *anim = ZAnim.m_CurAnim;
    const char *text;

    if (cmd->text > 0)
        text = GetString(cmd->text);
    else
        text = anim->GetName(cmd->name);
    ((C2DMessage_Q *)data_004366A0)->Add_Message(text, MSGTYPE_PLAYER, cmd->centered, 0, cmd->time);
    return true;
}

/* LIGHT: drive one of the anim's lights -- a local light (a CLight node) or a light map put on
 * the world's list (one made here when the node has none): on (0x400), its texture (1), placed
 * (8 the anim's argument point, 4 an offset, 2 a node's origin), its range (0x10, or keyed over
 * time 0x20), colour (0x40), opacity (0x80) and blend (0x100 selectors, 0x200 an expression);
 * over a time, then off (0x800, or when the node stops on exit) */
struct zanim_light_range_key {
    float time;
    float min;
    float max;
};

struct zanim_cmd_light {
    _zanim_cmd_hdr hdr;
    unsigned short flags;           /* 0x4 */
    unsigned char node;             /* 0x6: the node reference's index */
    unsigned char texture;          /* 0x7 */
    unsigned char pos_node;         /* 0x8 */
    unsigned char A : 2;            /* 0x9 */
    unsigned char B : 2;
    unsigned char C : 2;
    unsigned char D : 2;
    unsigned char _a[2];
    float min;                      /* 0xC */
    float max;                      /* 0x10 */
    CPnt3D offset;                  /* 0x14 */
    CPnt3D diffuse;                 /* 0x20 */
    float opacity;                  /* 0x2C */
    float alpha;                    /* 0x30 */
    short key_count;                /* 0x34 */
    short key_off;                  /* 0x36: from the record */
    short expr_len;                 /* 0x38 */
    short expr_off;                 /* 0x3A */
    float time;                     /* 0x3C */
};

bool zAnimLightTick(_zanim_cmd_hdr *hdr, float *dT)
{
    bool placed;
    bool done = true;
    zanim_cmd_light *cmd = (zanim_cmd_light *)hdr;
    _zanim_node_ref *ref;
    zdb::CLight *light = 0;
    zdb::CLightMap *map = 0;
    zdb::BLENDMODE blend;
    CZAnim *anim = ZAnim.m_CurAnim;

    blend.m_alphaWORD = 0x44;

    ref = anim->GetNodeRef(cmd->node);
    if (ref && ref->is_light) {
        if (ref->is_local_light)
            light = (zdb::CLight *)anim->GetNode(cmd->node, false);
        else
            map = (zdb::CLightMap *)anim->GetNode(cmd->node, false);
    }
    if (!ref && !light && !map)
        return true;
    if ((cmd->flags & 0x400) && ref) {
        if (ref->is_local_light && light) {
            light->SetActive(true);
        } else if (!ref->on_world_lightlist) {
            if (!map) {
                map = new zdb::CLightMap;
                if (map) {
                    map->SetName(anim->GetName(ref->name_index));
                    ref->node_ptr = map;
                    ref->created_here = 1;
                }
            }
            if (map) {
                ref->on_world_lightlist = 1;
                zdb::CWorld::m_world->AddLightMap(map);
            }
        }
    }
    if (!light && !map)
        return true;
    if ((cmd->flags & 1) && map) {
        CTexHandle *tex = anim->GetTexture(cmd->texture);

        if (tex)
            map->SetTexture(tex->m_texture);
    }
    CPnt3D pos(0.0f, 0.0f, 0.0f);

    placed = false;
    if (cmd->flags & 8) {
        CPnt3D *arg = anim->GetArgPnt3D();

        if (arg) {
            placed = true;
            pos = pos + *arg;
        }
    }
    if (cmd->flags & 4) {
        placed = true;
        pos = pos + cmd->offset;
    }
    if (cmd->flags & 2) {
        CNode *node = anim->GetNode(cmd->pos_node, false);

        if (node) {
            node->TransformToWorld(pos);
            placed = true;
        }
    }
    if (placed) {
        if (light) {
            light->SetPosition(pos);
            CPnt3D world(0.0f, 0.0f, 0.0f);

            light->TransformToWorld(world);
            light->m_WorldPosition = world;
        } else if (map) {
            map->SetPos(pos);
        }
    }
    if (cmd->flags & 0x10) {
        if (light)
            light->SetRange(cmd->min, cmd->max);
        else if (map)
            map->SetRange(cmd->min, cmd->max);
    }
    if (cmd->flags & 0x40) {
        if (light)
            light->m_diffuse = cmd->diffuse;
        else if (map)
            map->m_diffuse = cmd->diffuse;
    }
    if ((cmd->flags & 0x80) && map)
        map->m_opacity = cmd->opacity;
    if ((cmd->flags & 0x100) && map) {
        int fix = (int)(128.0f * cmd->alpha);

        if (fix < 0)
            fix = 0;
        if (fix > 255)
            fix = 255;
        unsigned char d = cmd->D;
        unsigned char c = cmd->C;
        unsigned char b = cmd->B;
        unsigned char a = cmd->A;

        blend.m_alpha.FIX = fix;
        blend.m_alpha.A = a;
        blend.m_alpha.B = b;
        blend.m_alpha.C = c;
        blend.m_alpha.D = d;
        map->m_blendmode = blend;
    }
    if (cmd->flags & 0x20) {
        zanim_light_range_key *keys = (zanim_light_range_key *)((char *)cmd + cmd->key_off);
        float t = *dT + ZAnim.m_CurSeq->cmd_timer;

        if (!(t <= keys[0].time)) {
            bool found = false;
            float min, max;
            int i;

            for (i = 0; i < cmd->key_count - 1; i++) {
                if (t <= keys[i + 1].time) {
                    float f = (t - keys[i].time) / (keys[i + 1].time - keys[i].time);

                    min = keys[i].min + f * (keys[i + 1].min - keys[i].min);
                    max = keys[i].max + f * (keys[i + 1].max - keys[i].max);
                    found = true;
                    break;
                }
            }
            if (found) {
                if (light)
                    light->SetRange(min, max);
                else if (map)
                    map->SetRange(min, max);
            } else if (light) {
                light->SetRange(keys[cmd->key_count - 1].min, keys[cmd->key_count - 1].max);
            } else if (map) {
                map->SetRange(keys[cmd->key_count - 1].min, keys[cmd->key_count - 1].max);
            }
        }
    }
    if ((cmd->flags & 0x200) && map) {
        zAnimAlphaExpr((GsAlpha *)&blend, (char *)cmd + cmd->expr_off, cmd->expr_len, *dT + ZAnim.m_CurSeq->cmd_timer);
        map->m_blendmode = blend;
    }
    float time = cmd->time;

    if (!(time <= 0.0f)) {
        float t = ZAnim.m_CurSeq->cmd_timer;
        float step = *dT;

        if (!(step + t <= time)) {
            done = true;
            *dT -= time - t;
        } else {
            done = false;
            *dT = 0.0f;
        }
    }
    if (done && ((cmd->flags & 0x800) || (ref && ref->stop_on_exit)) && ref) {
        if (ref->is_local_light && light) {
            light->SetActive(false);
        } else if (map && ref->on_world_lightlist) {
            ref->on_world_lightlist = 0;
            zdb::CWorld::m_world->DeleteLightMap(map);
        }
    }
    return done;
}

/* the screen's 3D blur, in the pipe after the iris effect: a level, an amount (a float kept as
 * its bits) and its blend */
struct BlurEffect {
    int level;                      /* 0x0 */
    int amount;                     /* 0x4 */
    unsigned long alpha;            /* 0x8: a GS ALPHA register */
};

class CPipe;
extern CPipe thePipe;
/* Z_PORT: through the host object; the PS2 build keeps the placeholders apart, as MW shares one %hi between accesses to one symbol */
#if Z_PORT
#define data_00488EA0 (*(BlurEffect *)((char *)&::thePipe + 0x6E0))   /* thePipe+0x6E0 */
#else
extern BlurEffect data_00488EA0;
#endif

/* BLUR3D: set the blur's level (flag 1) and amount (2), or drive the amount by an expression;
 * its blend from the record's selectors and alpha (4) or an expression (8); over a time */
struct zanim_cmd_blur {
    _zanim_cmd_hdr hdr;
    unsigned char flags;
    unsigned char level;
    unsigned char A : 2;
    unsigned char B : 2;
    unsigned char C : 2;
    unsigned char D : 2;
    unsigned char pad;
    float alpha;                    /* 0x8 */
    float amount;                   /* 0xC */
    unsigned short expr_len;        /* 0x10: the amount's */
    unsigned short expr_off;
    unsigned short alpha_expr_len;  /* 0x14 */
    unsigned short alpha_expr_off;
    float time;                     /* 0x18 */
};

extern "C" bool func_00264A40(_zanim_cmd_hdr *hdr, float *dT)
{
    GsAlpha alpha;
    bool done = true;
    zanim_cmd_blur *cmd = (zanim_cmd_blur *)hdr;

    *(unsigned long *)&alpha = 0x44;

    if (cmd->flags & 1)
        data_00488EA0.level = cmd->level;
    if (cmd->flags & 2) {
        int v;

        memcpy(&v, &cmd->amount, sizeof v);
        data_00488EA0.amount = v;
    }
    if (cmd->expr_len > 0) {
        float f;

        zAnimRGBAExpr((unsigned char *)&f, (char *)cmd + cmd->expr_off, cmd->expr_len, *dT + ZAnim.m_CurSeq->cmd_timer);
        int v;

        memcpy(&v, &f, sizeof v);
        data_00488EA0.amount = v;
    }
    if (cmd->flags & 4) {
        int fix = (int)(128.0f * cmd->alpha);

        if (fix < 0)
            fix = 0;
        if (fix > 255)
            fix = 255;
        unsigned char d = cmd->D;
        unsigned char c = cmd->C;
        unsigned char b = cmd->B;
        unsigned char a = cmd->A;

        alpha.FIX = fix;
        alpha.A = a;
        alpha.B = b;
        alpha.C = c;
        alpha.D = d;
        unsigned long v;

        memcpy(&v, &alpha, sizeof v);
        data_00488EA0.alpha = v;
    }
    if (cmd->flags & 8) {
        zAnimAlphaExpr(&alpha, (char *)cmd + cmd->alpha_expr_off, cmd->alpha_expr_len, *dT + ZAnim.m_CurSeq->cmd_timer);
        unsigned long v;

        memcpy(&v, &alpha, sizeof v);
        data_00488EA0.alpha = v;
    }
    float time = cmd->time;

    if (!(time <= 0.0f)) {
        float t = ZAnim.m_CurSeq->cmd_timer;
        float step = *dT;

        if (!(step + t <= time)) {
            done = true;
            *dT -= time - t;
        } else {
            done = false;
            *dT = 0.0f;
        }
    }
    return done;
}

/* a render-pipe effect (zrender's CPipeEffect: only its switch) */
class CPipeEffect {
public:
    void SetOn(bool on);   /* 0x33D100 */
};

/* the screen's iris effect (one global, a pipe effect) */
struct IrisEffect : public CPipeEffect {
    int mode;                       /* 0x0 */
    float f4;
    float f8;
    float fC;
    float f10;
    int i14;
    float rate18;                   /* -1 / time */
    float rate1C;
    int i20;
    unsigned char b24;
    unsigned char _25[3];
    unsigned long alpha;            /* 0x28: a GS ALPHA register */
    unsigned char _30[2];
    unsigned char b32;
};

/* Z_PORT: through the host object; the PS2 build keeps the placeholders apart, as MW shares one %hi between accesses to one symbol */
#if Z_PORT
#define data_00488E48 (*(IrisEffect *)((char *)&::thePipe + 0x688))   /* thePipe+0x688 */
#else
extern IrisEffect data_00488E48;
#endif

/* IRIS_EFFECT: set the iris effect's fields the flags name, its blend from the record's
 * selectors and alpha (0x8000) or an expression (0x10000), over a time */
struct zanim_cmd_iris {
    _zanim_cmd_hdr hdr;
    unsigned int flags : 24;
    unsigned int i20 : 8;
    unsigned char mode;
    unsigned char A : 2;
    unsigned char B : 2;
    unsigned char C : 2;
    unsigned char D : 2;
    unsigned char pad[2];
    float f4, f8, fC, f10;          /* 0xC */
    float time18, time1C;           /* 0x1C */
    float alpha;                    /* 0x24 */
    int i14;                        /* 0x28 */
    short expr_len;
    short expr_off;                 /* from the record */
    float time;                     /* 0x30 */
};

extern "C" bool func_00264610(_zanim_cmd_hdr *hdr, float *dT)
{
    bool done = true;
    zanim_cmd_iris *cmd = (zanim_cmd_iris *)hdr;
    GsAlpha alpha;

    *(unsigned long *)&alpha = 0x44;

    if (cmd->flags & 1) {
        if (cmd->flags & 2)
            data_00488E48.SetOn(true);
        else
            data_00488E48.SetOn(false);
    }
    if (cmd->flags & 4)
        data_00488E48.i20 = cmd->i20;
    if (cmd->flags & 8)
        data_00488E48.f4 = cmd->f4;
    if (cmd->flags & 0x10)
        data_00488E48.f8 = cmd->f8;
    if (cmd->flags & 0x20)
        data_00488E48.mode = cmd->mode;
    if (cmd->flags & 0x40)
        data_00488E48.i14 = cmd->i14;
    if (cmd->flags & 0x80)
        data_00488E48.fC = cmd->fC;
    if (cmd->flags & 0x100)
        data_00488E48.f10 = cmd->f10;
    if (cmd->flags & 0x200)
        data_00488E48.rate18 = -1.0f / cmd->time18;
    if (cmd->flags & 0x400)
        data_00488E48.rate1C = -1.0f / cmd->time1C;
    if (cmd->flags & 0x800) {
        if (cmd->flags & 0x1000)
            data_00488E48.b32 = 1;
        else
            data_00488E48.b32 = 0;
    }
    if (cmd->flags & 0x2000) {
        if (cmd->flags & 0x4000)
            data_00488E48.b24 = 1;
        else
            data_00488E48.b24 = 0;
    }
    if (cmd->flags & 0x8000) {
        int fix = (int)(128.0f * cmd->alpha);

        if (fix < 0)
            fix = 0;
        if (fix > 255)
            fix = 255;
        unsigned char d = cmd->D;
        unsigned char c = cmd->C;
        unsigned char b = cmd->B;
        unsigned char a = cmd->A;

        alpha.FIX = fix;
        alpha.A = a;
        alpha.B = b;
        alpha.C = c;
        alpha.D = d;
        unsigned long v;

        memcpy(&v, &alpha, sizeof v);
        data_00488E48.alpha = v;
    }
    if (cmd->flags & 0x10000) {
        zAnimAlphaExpr(&alpha, (char *)cmd + cmd->expr_off, cmd->expr_len, *dT + ZAnim.m_CurSeq->cmd_timer);
        unsigned long v;

        memcpy(&v, &alpha, sizeof v);
        data_00488E48.alpha = v;
    }
    float time = cmd->time;

    if (!(time <= 0.0f)) {
        float t = ZAnim.m_CurSeq->cmd_timer;
        float step = *dT;

        if (!(step + t <= time)) {
            done = true;
            *dT -= time - t;
        } else {
            done = false;
            *dT = 0.0f;
        }
    }
    return done;
}

/* TRUE_COLOR_SCALE: set the four true-colour scales (one per channel bit 0-3) -- their rgb
 * (flag 0x10) and/or their a (0x20) -- and/or drive them by an expression, seeded from the
 * first chosen channel, over a time (the four are zdb::CVisual::m_lensColor, the zoom's lens
 * colours; the expression's function is not named yet).
 * The loops test `i <= 3` (the target's `slti at` branches; `i < 4` puts the test in v0); the
 * channel search tests `first < 0` too and breaks (SequenceRunning's shape: entered at its test,
 * `channels` reloaded each pass, the found path threaded out), its counter shared with the last
 * loop (one variable: the last loop's i takes a1, the cursor a2, as the target's); the tail is
 * the sibling handlers' (the time in a local, the timer read before the step, `*dT -=`). */
struct zanim_cmd_truecolor {
    _zanim_cmd_hdr hdr;
    unsigned char channels;
    unsigned char pad[3];
    float r, g, b, a;
    short expr_len;
    short expr_off;                 /* from the record */
    float time;
};

static inline void SetRGB(PNT4D *c, float r, float g, float b)
{
    c->x = r;
    c->y = g;
    c->z = b;
}

extern "C" bool func_002642F0(_zanim_cmd_hdr *hdr, float *dT)
{
    bool done = true;
    zanim_cmd_truecolor *cmd = (zanim_cmd_truecolor *)hdr;

    if ((cmd->channels & 0x10) || (cmd->channels & 0x20)) {
        for (int i = 0; i <= 3; i++) {
            if (cmd->channels & (1 << i)) {
                if (cmd->channels & 0x10)
                    SetRGB(&zdb::CVisual::m_lensColor[i], cmd->r, cmd->g, cmd->b);
                if (cmd->channels & 0x20)
                    zdb::CVisual::m_lensColor[i].w = cmd->a;
            }
        }
    }
    if (cmd->expr_len > 0) {
        char *expr = (char *)cmd + cmd->expr_off;
        float t = *dT + ZAnim.m_CurSeq->cmd_timer;

        if (!(cmd->time <= 0.0f) && !(t <= cmd->time))
            t = cmd->time;
        int first = -1;
        int i;

        for (i = 0; first < 0 && i <= 3; i++) {
            if (cmd->channels & (1 << i)) {
                first = i;
                break;
            }
        }
        PNT4D c = { 0.0f, 0.0f, 0.0f, 0.0f };

        if (first >= 0) {
            PNT4D from = zdb::CVisual::m_lensColor[first];

            c = from;
        }
        zAnimColorExpr(&c, expr, cmd->expr_len, first, t);
        for (i = 0; i <= 3; i++)
            if (cmd->channels & (1 << i))
                (PNT4D &)zdb::CVisual::m_lensColor[i] = c;
    }
    float time = cmd->time;

    if (!(time <= 0.0f)) {
        float t = ZAnim.m_CurSeq->cmd_timer;
        float step = *dT;

        if (!(step + t <= time)) {
            done = true;
            *dT -= time - t;
        } else {
            done = false;
            *dT = 0.0f;
        }
    }
    return done;
}

/* SCALE_COLOR: the light maps' tint set toward a colour over a time -- all four channels (flag
 * 0x10), or each one whose bit (0-3) is set (zdb::CVisual's SetLightTints / SetLightTint, the
 * colour by value: MW passes its address in place) */
struct zanim_cmd_scalecolor {
    _zanim_cmd_hdr hdr;
    unsigned char channels;
    unsigned char pad[3];
    PNT4D color;
    float scale;
};

extern "C" bool func_00264580(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_scalecolor *cmd = (zanim_cmd_scalecolor *)hdr;

    if (cmd->channels & 0x10)
        zdb::CVisual::SetLightTints(cmd->color, cmd->scale);
    else {
        for (int i = 0; i < 4; i++)
            if (cmd->channels & (1 << i))
                zdb::CVisual::SetLightTint(cmd->color, i, cmd->scale);
    }
    return true;
}

/* a node of the current anim and a 16-bit argument: ACTIVE_STATE's state, NODE_ACTIVE's mode */
struct zanim_cmd_nodetest {
    _zanim_cmd_hdr hdr;
    unsigned short mode;
    unsigned short node;
};

/* RIPPLE: start a water ripple -- or find the one of that name -- at a point (plus the call
 * argument, flag 0x80) in a node's frame, then set what the flags say (vis_ripple.h) */
struct zanim_cmd_ripple {
    _zanim_cmd_hdr hdr;
    unsigned short flags;
    unsigned char name;
    unsigned char group;            /* an anim name (flag 1) or node */
    unsigned char node;
    unsigned char at;
    unsigned char pad[2];
    CPnt3D pos;                     /* 0xC */
    PNT3D offset;                   /* 0x18 */
    float a, b, c;                  /* 0x24 */
    float f30;
    float period;                   /* 0x34 */
    float f38;
    float f3C;
};

extern "C" bool func_00263F90(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_ripple *cmd = (zanim_cmd_ripple *)hdr;
    zdb::CWaterRipple *r;
    bool found;
    const char *name;
    CNode *at;
    CZAnim *anim = ZAnim.m_CurAnim;
    CPnt3D pos = CPnt3D::zero;

    at = anim->GetNode(cmd->at, false);
    pos = cmd->pos;
    if (cmd->flags & 0x80) {
        CPnt3D *arg = anim->GetArgPnt3D();

        if (arg)
            pos.Add(arg, &pos);
    }
    if (at)
        at->TransformToWorld(pos);
    r = 0;
    found = false;
    name = 0;
    if (cmd->name > 0) {
        name = anim->GetName(cmd->name);
        if (name)
            r = zdb::theWaterRippleManager.Find(name);
    }
    if (r)
        found = true;
    if (!r) {
        if (cmd->flags & 1)
            r = zdb::theWaterRippleManager.Create(anim->GetName(cmd->group), &pos, &cmd->period, cmd->a, cmd->b, cmd->c);
        else {
            CNode *n = anim->GetNode(cmd->group, false);

            if (n)
                r = zdb::theWaterRippleManager.Create(n, &pos, &cmd->period, cmd->a, cmd->b, cmd->c);
        }
        if (!r)
            r = zdb::theWaterRippleManager.Create(&pos, &cmd->period, cmd->a, cmd->b, cmd->c);
    }
    if (r) {
        if (name && !found)
            r->SetName(name);
        CNode *node = anim->GetNode(cmd->node, false);

        if (cmd->flags & 8)
            r->SetDir(&cmd->offset);
        if ((cmd->flags & 0x40) && !found)
            r->SetLevel(cmd->f30);
        if (node)
            r->m_follow = node;
        if (cmd->flags & 0x10) {
            float *p = 0;

            if (cmd->flags & 0x20)
                p = &cmd->f3C;
            r->SetRadius(p, cmd->f38);
        }
        if (cmd->flags & 2)
            r->SetTime(cmd->period);
    }
    return true;
}

/* RIPPLE_NODE_GROUP: gather world nodes into a water ripple group named by one of the anim's
 * names -- each name in the record a node's, or with a `*` a pattern every match of which is taken */
struct zanim_cmd_ripplegroup {
    _zanim_cmd_hdr hdr;
    unsigned char group;
    unsigned char count;
    unsigned char pad[2];
    int name[1];
};

extern "C" bool func_00263E20(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_ripplegroup *cmd = (zanim_cmd_ripplegroup *)hdr;
    CZAnim *anim = ZAnim.m_CurAnim;
    zdb::CWaterRippleGroup *group = zdb::theWaterRippleManager.GetGroup(anim->GetName(cmd->group));

    for (int i = 0; i < cmd->count; i++) {
        const char *name = anim->GetName(cmd->name[i]);

        if (strstr(name, "*")) {
            char *pattern = _strdup(name, 0, 0);

            for (const char *n = ZAnimWildcardInit(pattern); n; n = ZAnimWildcardNext()) {
                CNode *node = zdb::CWorld::m_world->FindChild(n, true);

                if (node)
                    group->Add(node);
            }
            _free(pattern, 0, 0);
        } else {
            CNode *node = zdb::CWorld::m_world->FindChild(name, true);

            if (node)
                group->Add(node);
        }
    }
    return true;
}

/* OBJECT_BLENDMODE: a node's alpha blend -- the four selectors two bits each, the fixed alpha
 * 128 * `alpha` -- optionally driven by an expression (flag 8) over a time; flags 1, 2, 4
 * passed on to the node (the two functions are not named yet) */
struct zanim_cmd_blendmode {
    _zanim_cmd_hdr hdr;
    unsigned long flags : 16;       /* (64-bit bitfields: the selectors are read with dsll32/dsrl32) */
    unsigned long node : 8;
    unsigned long A : 2;
    unsigned long B : 2;
    unsigned long C : 2;
    unsigned long D : 2;
    float alpha;
    short expr_len;
    short expr_off;                 /* from the record */
    float time;
};


bool zAnimObjectBlendModeTick(_zanim_cmd_hdr *hdr, float *dT)
{
    bool done;
    zanim_cmd_blendmode *cmd = (zanim_cmd_blendmode *)hdr;
    GsAlpha alpha;

    *(unsigned long *)&alpha = 0x44;        /* A 0, B 1, C 0, D 1: Cs - Cd, by As, plus Cd */
    done = true;
    CNode *node = ZAnim.m_CurAnim->GetNode(cmd->node, false);
    float step = *dT;
    bool b1 = false;
    bool b2 = false;
    bool b3 = false;

    if (!node)
        return true;
    float time = cmd->time;

    if (!(time <= 0.0f)) {
        float t = ZAnim.m_CurSeq->cmd_timer;

        if (!(step + t <= time)) {
            step = time - t;
            *dT -= step;
        } else {
            done = false;
            *dT = 0.0f;
        }
    }
    if (cmd->flags & 1)
        b1 = true;
    if (cmd->flags & 2)
        b2 = true;
    if (cmd->flags & 4)
        b3 = true;
    int fix = (int)(128.0f * cmd->alpha);
    if (fix < 0)
        fix = 0;
    if (fix > 255)
        fix = 255;
    unsigned char d = cmd->D;               /* (read last to first, into bytes: one load) */
    unsigned char c = cmd->C;
    unsigned char b = cmd->B;
    unsigned char a = cmd->A;

    alpha.FIX = fix;
    alpha.A = a;
    alpha.B = b;
    alpha.C = c;
    alpha.D = d;
    if (cmd->flags & 8)
        zAnimAlphaExpr(&alpha, (char *)cmd + cmd->expr_off, cmd->expr_len, step + ZAnim.m_CurSeq->cmd_timer);
    node->SetBlendMode(*(const zdb::BLENDMODE *)&alpha, b1, b2, b3);
    return done;
}

/* make a node of the current anim active (state 1) or inactive (anything else) */
bool zAnimObjectActiveStateTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_nodetest *cmd = (zanim_cmd_nodetest *)hdr;
    CNode *node = ZAnim.m_CurAnim->GetNode(cmd->node, false);

    if (node) {
        if (cmd->mode == 1)
            node->SetActive(true);
        else
            node->SetActive(false);
    }
    return true;
}

struct zanim_cmd_sequence {
    _zanim_cmd_hdr hdr;
    unsigned char name;             /* a sequence or call-anim index; 0 is the current anim */
};

/* end of a while loop: back to its test */
struct zanim_cmd_endwhile {
    _zanim_cmd_hdr hdr;
    unsigned char pad[2];
    unsigned short target;          /* the while command's offset */
};

/* a while loop: its expression follows the record */
struct zanim_cmd_while {
    _zanim_cmd_hdr hdr;
    unsigned char done;             /* bit 0: the loop has been left */
    unsigned char pad;
    unsigned short target;          /* past the matching endwhile */
};

struct zanim_cmd_weight {
    _zanim_cmd_hdr hdr;
    float weight;                   /* the chance of going on, 0 to 1 */
};


/* SCROLL_MOTION's begin: the reference node's place in the world kept in the record, and
 * something started on the moving node (two calls not named yet) whose handle is kept too */
struct zanim_cmd_scroll {
    _zanim_cmd_hdr hdr;
    unsigned short flags;
    unsigned char node;
    unsigned char ref;
    CPnt3D pos;
    unsigned char _14[0x2C];
    int handle;                     /* 0x40 */
};


extern "C" void func_00260FB0(_zanim_cmd_hdr *hdr)
{
    zanim_cmd_scroll *cmd = (zanim_cmd_scroll *)hdr;
    CNode *node;
    CZAnim *anim = ZAnim.m_CurAnim;

    node = anim->GetNode(cmd->node, false);
    if (node) {
        CNode *ref = anim->GetNode(cmd->ref, false);

        if (ref) {
            cmd->pos = CPnt3D::zero;
            ref->TransformToWorld(cmd->pos);
            cmd->handle = node->ScrollTexture(0, 0.0f, 0.0f, true, -1);
            zdb::theTextureFXManager.SetSpeed(cmd->handle, 0.0f, 0.0f);
        }
    }
}

/* WHEEL_MOTION: turn a wheel by the distance its node has moved since the last frame -- the
 * wheel's place kept in the record -- forwards or back by the side of a reference node it went */
struct zanim_cmd_wheel {
    _zanim_cmd_hdr hdr;
    unsigned char flags;            /* 1: timed */
    unsigned char pad;
    unsigned char node;
    unsigned char ref;
    CPnt3D pos;                     /* 0x8: where the wheel was */
    PNT3D forward;                  /* 0x14: in the reference node's frame */
    CPnt3D axis;                    /* 0x20 */
    float scale;                    /* 0x2C: turn per unit moved */
    float time;                     /* 0x30 */
};


extern "C" bool func_00261080(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_wheel *cmd = (zanim_cmd_wheel *)hdr;
    bool done = false;
    CNode *wheel = ZAnim.m_CurAnim->GetNode(cmd->node, false);

    if (!wheel)
        return true;
    CNode *ref = ZAnim.m_CurAnim->GetNode(cmd->ref, false);

    if (!ref)
        return true;
    CPnt3D pos(0.0f, 0.0f, 0.0f);

    wheel->TransformToWorld(pos);
    CPnt3D at(0.0f, 0.0f, 0.0f);

    ref->TransformToWorld(at);
    CPnt3D fwd(cmd->forward.x, cmd->forward.y, cmd->forward.z);

    ref->TransformToWorld(fwd);
    float dz = fwd.z - at.z;
    float dx = fwd.x - at.x;
    CPnt3D moved = pos - cmd->pos;
    float len = sqrtf(moved.x * moved.x + moved.y * moved.y + moved.z * moved.z);
    float angle = -(len * cmd->scale);

    if (dx * moved.x + dz * moved.z < 0.0f)
        angle *= -1.0f;
    CPnt3D rot = cmd->axis * angle;
    CQuat cur;

    wheel->GetRotation(&cur);
    CQuat spin;

    spin.MakeYXZRot(rot.y, rot.x, rot.z);
    CQuat q;

    cur.Mul(&spin, &q);
    q.Normalize();
    wheel->SetRotation(q);
    cmd->pos = pos;
    if (cmd->flags & 1) {
        float t = ZAnim.m_CurSeq->cmd_timer;
        float time = cmd->time;
        float step = *dT;

        if (!(step + t <= time)) {
            done = true;
            *dT = step - (time - t);
        } else {
            *dT = 0.0f;
            done = false;
        }
    }
    return done;
}

extern "C" void func_00261300(_zanim_cmd_hdr *hdr)
{
    zanim_cmd_wheel *cmd = (zanim_cmd_wheel *)hdr;
    CNode *node = ZAnim.m_CurAnim->GetNode(cmd->node, false);

    if (node) {
        cmd->pos = CPnt3D::zero;
        node->TransformToWorld(cmd->pos);
    }
}

/* 2D helpers through out-parameters (the names are ours) */
static inline void Set2D(PNT2D *out, float x, float y)
{
    out->x = x;
    out->y = y;
}

static inline void Sub2D(PNT2D *out, const PNT2D *a, const PNT2D *b)
{
    out->x = a->x - b->x;
    out->y = a->y - b->y;
}

static inline void Mul2D(PNT2D *out, const PNT2D *a, const PNT2D *b)
{
    out->x = a->x * b->x;
    out->y = a->y * b->y;
}

static inline void Scale2D(PNT2D *out, const PNT2D *a, float s)
{
    out->x = a->x * s;
    out->y = a->y * s;
}

/* SCROLL_MOTION: scroll a texture by how far a node has moved -- the point a node carries,
 * reflected about its up axis through the centre a second node gives, in x/z since the last
 * tick (flag 8); else the second node's own travel, signed by its heading against the point it
 * carries. Flags 2 and 4 pass on to the scroll; 1 makes it timed. */
struct zanim_cmd_scroll_motion {
    _zanim_cmd_hdr hdr;
    unsigned char timed : 1;        /* 0x4 */
    unsigned char a : 1;
    unsigned char b : 1;
    unsigned char reflect : 1;
    unsigned char has_up : 1;
    unsigned char _bits : 3;
    unsigned char _5;
    unsigned char node;             /* 0x6 */
    unsigned char center;           /* 0x7 */
    CPnt3D last;                    /* 0x8 */
    CPnt3D local;                   /* 0x14: the centre node's point */
    CPnt3D point;                   /* 0x20: the moving node's point */
    CPnt3D up;                      /* 0x2C */
    float su;                       /* 0x38 */
    float sv;                       /* 0x3C */
    int handle;                     /* 0x40 */
    float time;                     /* 0x44 */
};

/* OPEN, 9 instructions (the target's size, 0x468; 221 before the engine core's round 27, 11 before the object of each
 * GetNode went through TickAnim, round 28): the first read of cmd->node through a0 where the target has s3 (a0's a valid
 * copy source there: the copy forward is below the IR -- a `const`, int or enum copy alike; TickAnim directly on that
 * call: 0x460), and the length's registers: the
 * target's z (f3) is numbered above the sum (`igreplay --cls 1 --want` over z: only v33 -> 112.5 or
 * 113.5, a code-generation register though it is read again by the dot; no spelling found). Closed in
 * round 27: the frame's two holes -- an unused local whose address is taken in a pointer keeps its slot
 * at no code cost (FrameHole2D, the second through an inline so it sits below the operator-'s result);
 * the anim loaded ahead of the command's copy (the anim then cannot coalesce with a0, still live:
 * the target's `lw v0; ...; move a0,v0`), `cmd` declared first and assigned after; dc's x and z in
 * locals (one load each, read by the length and the dot); pos built field by field (x's load first). */
/* 8 bytes of the frame no code touches (ours, a modelling device: an unused local whose address is
 * taken keeps its slot; an inline's, so below the caller's objects in the frame) */
static inline void FrameHole2D()
{
    PNT2D hole;
    PNT2D *p = &hole;
}

extern "C" bool func_00260B40(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_scroll_motion *cmd;
    bool done = false;
    CZAnim *anim = TickAnim(ZAnim.m_CurAnim);

    cmd = (zanim_cmd_scroll_motion *)hdr;
    CNode *node = anim->GetNode(cmd->node, false);

    if (!node)
        return true;
    CNode *center = TickAnim(ZAnim.m_CurAnim)->GetNode(cmd->center, false);
    if (!center)
        return true;
    CPnt3D c(0.0f, 0.0f, 0.0f);

    center->TransformToWorld(c);
    if (cmd->reflect) {
        CMatrix mtw;

        node->BuildMTW(mtw);
        CPnt3D p(cmd->point.x, cmd->point.y, cmd->point.z);

        mtw.Transform(&p, 1);
        CPnt3D up(0.0f, 1.0f, 0.0f);

        if (cmd->has_up)
            up = cmd->up;
        TransformVectors(&mtw, &up, &up, 1);
        CPnt3D d;

        p.Sub(&c, &d);
        CPnt3D r = d.Reflect(&up);

        r += p;
        PNT2D pos;
        PNT2D hole;
        PNT2D delta;
        PNT2D s;
        PNT2D *ph = &hole;

        pos.x = r.x;
        pos.y = r.z;
        Sub2D(&delta, &pos, (PNT2D *)&cmd->last);
        Mul2D(&s, (PNT2D *)&cmd->su, &delta);
        if (fabsf(s.x) > 0.001f || fabsf(s.y) > 0.001f)
            zdb::theTextureFXManager.Scroll(cmd->handle, s.x, s.y, cmd->a, cmd->b);
        cmd->last.x = pos.x;
        cmd->last.y = pos.y;
    } else {
        CPnt3D q(cmd->local.x, cmd->local.y, cmd->local.z);

        center->TransformToWorld(q);
        CPnt3D dq(q.x - c.x, q.y - c.y, q.z - c.z);
        CPnt3D dc = c - cmd->last;

        FrameHole2D();
        cmd->last = c;
        const float x = dc.x;
        const float z = dc.z;
        float len = sqrtf(x * x + dc.y * dc.y + z * z);

        if (dq.x * x + dq.z * z < 0.0f)
            len = -len;
        PNT2D s;

        Scale2D(&s, (PNT2D *)&cmd->su, len);
        zdb::theTextureFXManager.Scroll(cmd->handle, s.x, s.y, cmd->a, cmd->b);
    }
    if (cmd->timed) {
        float step = *dT;
        float t = ZAnim.m_CurSeq->cmd_timer;

        if (!(step + t <= cmd->time)) {
            done = true;
            *dT = step - (cmd->time - t);
        } else {
            *dT = 0.0f;
            done = false;
        }
    }
    return done;
}

/* OBJECT_MOTION_FROM_TO's speed profile (SOCOM 1's CZAnimFromToAcc): speed up from v0 to v1 at a1,
 * hold v1, slow to v2 at a2, along a direction -- phase 1, 2, 3 for t1, t2, t3 seconds */
class CZAnimFromToAcc {
public:
    float v0;                       /* 0x0 */
    float v1;                       /* 0x4 */
    float v2;                       /* 0x8 */
    float a1;                       /* 0xC */
    float a2;                       /* 0x10 */
    float t1;                       /* 0x14 */
    float t2;                       /* 0x18 */
    float t3;                       /* 0x1C */
    float t;                        /* 0x20: into the phase */
    float v;                        /* 0x24 */
    CPnt3D dir;                     /* 0x28 */
    unsigned char phase;            /* 0x34 */

    void Tick(float dT, CPnt3D *pos);
    float ComputeRunTime(CPnt3D *from, CPnt3D *to);
};

/* the distance covered from speed v at acceleration a in time t */
static inline float AccDist(float v, float a, float t)
{
    return v * t + 0.5f * a * t * t;
}

/* the profile's times for the distance between the points, and the whole run's: where the
 * distance is too short to reach v1, the top speed is bisected down to fit.
 * Byte-exact since the engine core's round 27 (open since round 4). The target's 0.5f comes right
 * after the call, ahead of the distance's copy (whose source pointer then takes a1), because `lo` is
 * set only after the difference: its `mtc1 zero` ahead of them took the pre-RA scheduler's earlier
 * slot, the 0.5f behind the copy's source pointer. The first pass's v1 in a local and hi declared
 * first are each load-bearing (each was a register or a reload off). */
float CZAnimFromToAcc::ComputeRunTime(CPnt3D *from, CPnt3D *to)
{
    float dist = (*from - *to).Length();
    float hi;
    float top = v1;

    t1 = (top - v0) / a1;
    t3 = (v2 - top) / a2;
    float acc = AccDist(v0, a1, t1) + AccDist(top, a2, t3);
    float diff = dist - acc;
    float lo = 0.0f;
    if (diff < 0.0f) {
        hi = v1;
        while (fabsf(diff) > 0.0001f) {
            float mid = 0.5f * (hi + lo);

            t1 = (mid - v0) / a1;
            t3 = (v2 - mid) / a2;
            acc = AccDist(v0, a1, t1) + AccDist(mid, a2, t3);
            diff = dist - acc;
            if (diff < 0.0f)
                hi = mid;
            else if (diff > 0.0f)
                lo = mid;
        }
    }
    dist -= acc;
    float run = t1 + t3;
    if (dist > 0.0f) {
        t2 = dist / v1;
        run += t2;
    } else
        t2 = 0.0f;
    return run;
}

/* move a point along the profile for a time, phase after phase */
void CZAnimFromToAcc::Tick(float dT, CPnt3D *pos)
{
    CPnt3D d;

    while (dT > 0.0f) {
        float step = dT;

        switch (phase) {
        case 1:
            if (t + dT > t1) {
                step = t1 - t;
                t = 0.0f;
                dT -= step;
                if (t2 > 0.0f)
                    phase = 2;
                else
                    phase = 3;
            } else {
                t += dT;
                dT = 0.0f;
            }
            v += a1 * step;
            break;
        case 2:
            v = v1;
            if (t + dT > t2) {
                step = t2 - t;
                t = 0.0f;
                phase = 3;
                dT -= step;
            } else {
                t += dT;
                dT = 0.0f;
            }
            break;
        case 3:
            v += a2 * dT;
            t += dT;
            dT = 0.0f;
            break;
        default:
            dT = 0.0f;
            break;
        }
        d = dir * v;
        *pos += d * step;
    }
}

/* OBJECT_MOTION_FROM_TO: a node moved, turned and scaled from one state to another over a time.
 * Flags: 1 the goals relative to the start, 2 keep the node's place, 4 and 0x10 the start and the
 * goal from the anim's argument, 0x20 the start rotation set rather than read, 0x40 turn, 0x80 the
 * goal rotation a node's, 0x100 the start scale set, 0x200 scale, 0x400 the goal from valves,
 * 0x800/0x1000 move on the speed profile, 0x2000 leave the node where the motion ends */
struct zanim_cmd_from_to {
    _zanim_cmd_hdr hdr;
    unsigned short flags;           /* 0x4 */
    unsigned char node;             /* 0x6 */
    unsigned char _7;
    unsigned char rot_node;         /* 0x8 */
    unsigned char valve[3];         /* 0x9: the goal's x, y, z, as valve name indices */
    unsigned short pos;             /* 0xC: the position record's offset, 0 none */
    unsigned short path;            /* 0xE: the speed profile's */
    CQuat from;                     /* 0x10 */
    CQuat to;                       /* 0x20 */
    unsigned short scale;           /* 0x30: the scale record's */
    unsigned short _32;
    float time;                     /* 0x34 */
};

struct zanim_from_to_pos {
    unsigned char from_node : 1;    /* the start a node's origin */
    unsigned char to_node : 1;      /* the goal a node's origin */
    unsigned char by_speed : 1;     /* the time from the distance at `speed` */
    unsigned char _bits : 5;
    unsigned char _1;
    unsigned char from_index;       /* 0x2 */
    unsigned char to_index;         /* 0x3 */
    CPnt3D from;                    /* 0x4 */
    CPnt3D to;                      /* 0x10 */
    CPnt3D vel;                     /* 0x1C */
    float speed;                    /* 0x28 */
};

struct zanim_from_to_scale {
    CPnt3D from;                    /* 0x0 */
    CPnt3D to;                      /* 0xC */
    CPnt3D rate;                    /* 0x18 */
};

/* the goal, relative to the start or not: by value, each return built in the caller's local (the
 * begin keeps exactly that -- an inline ternary selects a pointer and copies after; the name is
 * ours) */
static inline CPnt3D FromToGoal(zanim_cmd_from_to *cmd, zanim_from_to_pos *pos)
{
    if (cmd->flags & 1)
        return pos->from + pos->to;
    return pos->to;
}

/* Byte-exact since the engine core's round 27 (34 off since round 4; "the anim takes the lowest saved
 * register wherever it is declared" was the scale pointer: a block-local declared last, coloured
 * first, took s0, and the anim, not interfering with it, took s0 too). The target's holders read off
 * the replay's colouring order: path s5, pos s4, set s3, anim and the scale pointer s2, cmd s1, node
 * s0 -- which is the declaration order below, the scale pointer declared at the top. */
void zAnimObjectMotionFromToBegin(_zanim_cmd_hdr *hdr)
{
    CZAnimFromToAcc *path;
    zanim_from_to_pos *pos;
    bool set;
    CZAnim *anim = ZAnim.m_CurAnim;
    zanim_from_to_scale *s;
    zanim_cmd_from_to *cmd = (zanim_cmd_from_to *)hdr;
    CNode *node = anim->GetNode(cmd->node, false);

    if (!node)
        return;
    path = 0;
    if ((cmd->flags & 0x800) || (cmd->flags & 0x1000))
        path = (CZAnimFromToAcc *)((char *)cmd + cmd->path);
    pos = 0;
    if (cmd->pos != 0)
        pos = (zanim_from_to_pos *)((char *)cmd + cmd->pos);
    if ((cmd->flags & 0x418) || (pos && pos->to_node)) {
        set = false;

        if (pos && pos->from_node) {
            CNode *from = ZAnim.m_CurAnim->GetNode(pos->from_index, false);

            if (from) {
                pos->from = CPnt3D::zero;
                from->TransformToWorld(pos->from);
                set = true;
            }
        } else if (cmd->flags & 4) {
            CPnt3D *arg = anim->GetArgPnt3D();

            if (arg && pos) {
                set = true;
                pos->from = *arg;
            }
        } else if (!(cmd->flags & 2) && pos) {
            set = true;
            /* the translation row read in place: GetPosition's by-value copy is not here */
            pos->from = *(const CPnt3D *)node->m_matrix.m_matrix[3];
        }
        if (pos)
            node->SetPosition(pos->from.x, pos->from.y, pos->from.z);
        if (pos && pos->to_node) {
            CNode *to = ZAnim.m_CurAnim->GetNode(pos->to_index, false);

            if (to) {
                pos->to = CPnt3D::zero;
                to->TransformToWorld(pos->to);
                set = true;
            }
        } else if (cmd->flags & 0x10) {
            CPnt3D *arg = anim->GetArgPnt3D();

            if (pos && arg)
                pos->to = *arg;
            set = true;
        } else if (cmd->flags & 0x400) {
            if (pos) {
                CValve *v = CValve::GetByName(anim->GetName(cmd->valve[0]));

                pos->to.x = v ? (float)v->m_value : 0.0f;
                v = CValve::GetByName(anim->GetName(cmd->valve[1]));
                pos->to.y = v ? (float)v->m_value : 0.0f;
                v = CValve::GetByName(anim->GetName(cmd->valve[2]));
                pos->to.z = v ? (float)v->m_value : 0.0f;
            }
            set = true;
        }
        if (pos && pos->by_speed) {
            CPnt3D to = FromToGoal(cmd, pos);
            CPnt3D d = to - pos->from;

            cmd->time = d.Length() / pos->speed;
        }
        if (!(cmd->flags & 2) || (pos && pos->by_speed) || set) {
            if (pos) {
                CPnt3D to = FromToGoal(cmd, pos);
                float rate = 1.0f / cmd->time;
                pos->vel = (to - pos->from) * rate;
            }
        }
        if (path && set && pos)
            cmd->time = path->ComputeRunTime(&pos->from, &pos->to);
    }
    if (((cmd->flags & 0x800) || (cmd->flags & 0x1000)) && pos) {
        CPnt3D d = pos->to - pos->from;

        path->t = 0.0f;
        if (path->t1 > 0.0f) {
            path->phase = 1;
            path->v = path->v0;
        } else if (path->t2 > 0.0f) {
            path->phase = 2;
            path->v = path->v1;
        } else if (path->t3 > 0.0f) {
            path->phase = 3;
            path->v = path->v1;
        }
        path->dir = d;
        path->dir.Normalize();
    }
    if (cmd->flags & 0x40) {
        if (cmd->flags & 1)
            node->GetRotation(&cmd->from);
        else if (cmd->flags & 0x20)
            node->SetRotation(cmd->from);
        else
            node->GetRotation(&cmd->from);
        if (cmd->flags & 0x80) {
            CNode *goal = ZAnim.m_CurAnim->GetNode(cmd->rot_node, false);

            if (goal)
                goal->GetRotation(&cmd->to);
        }
    }
    if ((cmd->flags & 0x200) && cmd->scale != 0) {
        s = (zanim_from_to_scale *)((char *)cmd + cmd->scale);

        if (cmd->flags & 0x100)
            node->SetScale(&s->from);
        else
            node->GetScale(&s->from);
        if (!(cmd->flags & 0x100)) {
            float rate = 1.0f / cmd->time;
            CPnt3D to;

            if (cmd->flags & 1) {
                to.x = s->from.x * s->to.x;
                to.y = s->from.y * s->to.y;
                to.z = s->from.z * s->to.z;
            } else {
                to.x = s->to.x;
                to.y = s->to.y;
                to.z = s->to.z;
            }
            s->rate = (to - s->from) * rate;
        }
    }
}

/* the motion's step: on the last, every track set to its goal */
bool zAnimObjectMotionFromToTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_from_to *cmd = (zanim_cmd_from_to *)hdr;
    CNode *node = ZAnim.m_CurAnim->GetNode(cmd->node, false);
    bool done;

    if (!node)
        return true;
    float step = *dT;
    float t = ZAnim.m_CurSeq->cmd_timer;
    if (!(step + t <= cmd->time)) {
        done = true;
        step = cmd->time - t;
        *dT -= step;
    } else {
        *dT = 0.0f;
        done = false;
    }
    float at = step + ZAnim.m_CurSeq->cmd_timer;
    zanim_from_to_pos *pos = 0;
    if (cmd->pos != 0)
        pos = (zanim_from_to_pos *)((char *)cmd + cmd->pos);
    if (done) {
        if ((cmd->flags & 0x200) && cmd->scale != 0) {
            zanim_from_to_scale *s = (zanim_from_to_scale *)((char *)cmd + cmd->scale);
            CPnt3D scale;

            if (cmd->flags & 1) {
                scale.x = s->from.x * s->to.x;
                scale.y = s->from.y * s->to.y;
                scale.z = s->from.z * s->to.z;
            } else {
                scale.x = s->to.x;
                scale.y = s->to.y;
                scale.z = s->to.z;
            }
            node->SetScale(&scale);
        }
        if (cmd->flags & 0x40) {
            CQuat q;

            if (cmd->flags & 1)
                q = cmd->to * cmd->from;
            else
                q = cmd->to;
            node->SetRotation(q);
        }
        if (((cmd->flags & 0x418) || (pos && pos->to_node)) && !(cmd->flags & 0x2000) && pos) {
            CPnt3D p;

            if (cmd->flags & 1)
                p = pos->from + pos->to;
            else
                p = pos->to;
            node->SetPosition(p.x, p.y, p.z);
        }
    } else {
        if ((cmd->flags & 0x18) || (pos && pos->to_node)) {
            CPnt3D p = node->GetPosition();

            if ((cmd->flags & 0x800) || (cmd->flags & 0x1000))
                ((CZAnimFromToAcc *)((char *)cmd + cmd->path))->Tick(step, &p);
            else if (pos)
                p += pos->vel * step;
            node->SetPosition(p.x, p.y, p.z);
        }
        if (cmd->flags & 0x40) {
            CQuat q;
            CQuat to;

            if (cmd->flags & 1)
                to = cmd->to * cmd->from;
            else
                to = cmd->to;
            cmd->from.Slerp(&to, at / cmd->time, &q);
            node->SetRotation(q);
        }
        if (cmd->flags & 0x200) {
            unsigned short off = cmd->scale;

            if (off) {
                CPnt3D scale;

                node->GetScale(&scale);
                scale += ((zanim_from_to_scale *)((char *)cmd + off))->rate * step;
                node->SetScale(&scale);
            }
        }
    }
    return done;
}

/* fade a node's opacity from one value to another over a time on the command's clock */
struct zanim_cmd_opacity {
    _zanim_cmd_hdr hdr;
    unsigned short node;
    unsigned short pad;
    float from;
    float to;
    float rate;                     /* per second */
    float time;
};

void zAnimObjectOpacityFromToBegin(_zanim_cmd_hdr *hdr)
{
    zanim_cmd_opacity *cmd = (zanim_cmd_opacity *)hdr;
    CNode *node = ZAnim.m_CurAnim->GetNode(cmd->node, false);

    if (node)
        node->m_Opacity = cmd->from;
}

/* the faded opacity taken into a local, stepped and stored back: `node->m_Opacity += ...` swaps the
 * blend's two FPRs (5 instructions), a cast on the sum keeps only the product's */
bool zAnimObjectOpacityFromToTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_opacity *cmd = (zanim_cmd_opacity *)hdr;
    CNode *node = ZAnim.m_CurAnim->GetNode(cmd->node, false);
    bool done;

    if (!node)
        return true;
    float step = *dT;
    float t = ZAnim.m_CurSeq->cmd_timer;
    if (!(step + t <= cmd->time)) {
        done = true;
        step = cmd->time - t;
        *dT -= step;
    } else {
        *dT = 0.0f;
        done = false;
    }
    if (done) {
        node->m_Opacity = cmd->to;
    } else {
        float o = node->m_Opacity;

        o += cmd->rate * step;
        node->m_Opacity = o;
    }
    return done;
}

/* OBJECT_MOTION_SI_SCRIPT: several nodes each run a motion script (one of the anim set's), 0x3C
 * bytes a node, each record laid out as a command of its own (the names are apply_script_frame's
 * mangling; the fields are read off the code) */
struct _zanim_object_motion_script {
    _zanim_cmd_hdr hdr;
    unsigned char flags;            /* 0x4: 1 relative to `origin`, 0x10 each frame's key as it is */
    unsigned char node;             /* 0x5 */
    unsigned char _6;
    unsigned char script;           /* 0x7: the set's script index */
    unsigned char _8[4];
    float time;                     /* 0xC: into the current frame */
    int offset;                     /* 0x10: the current frame's, into the script's data */
    CPnt3D origin;                  /* 0x14 */
    unsigned char _20[0x18];
    int frames;                     /* 0x38: frames run */
};

/* a script frame: this header, then a track for each flag -- 1 the position, 2 the rotation, 4
 * one the player skips */
struct zanim_script_frame_header {
    unsigned int flags;             /* 0x0 */
    float start;                    /* 0x4: on the sequence's clock */
    float end;                      /* 0x8 */
    int _c;
};

/* a track: the key, its rate (a linear script) and a cubic in the frame's time per axis (a
 * spline script, whose key is the cubics' constant terms) */
struct zanim_script_track {
    CQuat key;                      /* 0x0: x, y, z a position */
    CPnt3D rate;                    /* 0x10: a rotation's as the log of a quaternion */
    float _1c;
    float spline[3][4];             /* 0x20: per axis a + u(b + u(c + u d)) */
};

/* Play a frame of the script from time t for up to *dT: wait for its start, then move the node
 * along it to its end -- on into the next frame without a stop when that frame carries the same
 * tracks and starts by then. Returns the time used, *dT left what is not.
 * Byte-exact since the engine core's round 27 (13 off since round 3). `used` and the long-lived value
 * (`*dT`'s common subexpression, shared with the test by the else arm) took each other's $f20 / $f21:
 * the arm's `step = *dT` coalesced into the common subexpression's temporary, numbered above `used`,
 * because a reused `step` splits that web off (IRO_SplitLifetimes: the earliest definition keeps the
 * name, a later web takes a number after everything). With the early return's step a local of its own,
 * `step` has one web, keeps its name, and declared ahead of `used` holds the value below it. */
float apply_script_frame(_zanim_object_motion_script *cmd, _zanim_si_script *script, CNode *node,
                         zanim_script_frame_header *frame, float t, float *dT)
{
    float step;
    float used = 0.0f;

    if (t + *dT < frame->start) {
        float wait = *dT;

        *dT = 0.0f;
        return wait;
    }
    if (t < frame->start) {
        used = frame->start - t;
        t = frame->start;
        *dT -= used;
    }
    if (t + *dT > frame->end) {
        int offset = cmd->offset;
        float time = cmd->time;

        cmd->frames++;
        cmd->offset += 16;
        if (frame->flags & 1)
            cmd->offset += 80;
        if (frame->flags & 2)
            cmd->offset += 80;
        if (frame->flags & 4)
            cmd->offset += 80;
        cmd->time = 0.0f;
        if (cmd->offset < script->script_data_size) {
            zanim_script_frame_header *next =
                (zanim_script_frame_header *)&((int *)script->script_data)[(unsigned int)cmd->offset / 4];

            if (next->flags == frame->flags && t + *dT > next->start) {
                float left = frame->end - t;

                *dT -= left;
                used += left;
                cmd->time = frame->end;
                cmd->offset = offset;
                return used;
            }
        }
        cmd->offset = offset;
        cmd->time = time;
        cmd->frames--;
        step = frame->end - t;
    } else
        step = *dT;
    cmd->time += step;
    zanim_script_track *keys = (zanim_script_track *)(frame + 1);
    if (frame->flags & 1) {
        float x, y, z;

        if (cmd->flags & 0x10) {
            if (script->spline_interp) {
                x = keys->spline[0][0];
                y = keys->spline[1][0];
                z = keys->spline[2][0];
            } else {
                x = keys->key.vec.x;
                y = keys->key.vec.y;
                z = keys->key.vec.z;
            }
        } else if (script->spline_interp) {
            x = keys->spline[0][0] + cmd->time * (keys->spline[0][1] + cmd->time * (keys->spline[0][2] + cmd->time * keys->spline[0][3]));
            y = keys->spline[1][0] + cmd->time * (keys->spline[1][1] + cmd->time * (keys->spline[1][2] + cmd->time * keys->spline[1][3]));
            z = keys->spline[2][0] + cmd->time * (keys->spline[2][1] + cmd->time * (keys->spline[2][2] + cmd->time * keys->spline[2][3]));
        } else {
            x = keys->key.vec.x + keys->rate.x * cmd->time;
            y = keys->key.vec.y + keys->rate.y * cmd->time;
            z = keys->key.vec.z + keys->rate.z * cmd->time;
        }
        if (cmd->flags & 1) {
            x += cmd->origin.x;
            y += cmd->origin.y;
            z += cmd->origin.z;
        }
        node->SetPosition(x, y, z);
        keys++;
    }
    if (frame->flags & 2) {
        CQuat q;

        if (cmd->flags & 0x10) {
            q = keys->key;
        } else {
            CPnt3D v;
            CQuat e;

            if (script->spline_interp) {
                v.x = keys->spline[0][0] + cmd->time * (keys->spline[0][1] + cmd->time * (keys->spline[0][2] + cmd->time * keys->spline[0][3]));
                v.y = keys->spline[1][0] + cmd->time * (keys->spline[1][1] + cmd->time * (keys->spline[1][2] + cmd->time * keys->spline[1][3]));
                v.z = keys->spline[2][0] + cmd->time * (keys->spline[2][1] + cmd->time * (keys->spline[2][2] + cmd->time * keys->spline[2][3]));
            } else {
                v = keys->rate * cmd->time;
            }
            e.Exp(&v);
            e.Mul(&keys->key, &q);
            q.Normalize();
        }
        node->SetRotation(q);
    }
    used += step;
    *dT -= step;
    return used;
}

/* one node's script, frame after frame until the time runs out or the script does */
bool zAnimObjectMotionScriptTick(_zanim_cmd_hdr *hdr, float *dT)
{
    bool done = false;
    _zanim_object_motion_script *cmd = (_zanim_object_motion_script *)hdr;
    CZAnim *anim = ZAnim.m_CurAnim;

    if (cmd == 0 || cmd->node == 0)     /* `!cmd->node` re-extends the byte for the call */
        return true;
    CNode *node = anim->GetNode(cmd->node, false);
    if (!node)
        return true;
    int index = cmd->script;
    CZAnimSet *set = ZAnim.GetAnimSet(anim->m_animset_index);
    _zanim_si_script *script = set ? set->SIScript(index) : 0;
    if (!script)
        return true;
    float t = ZAnim.m_CurSeq->cmd_timer;
    if (cmd->offset >= script->script_data_size) {
        done = true;
    } else {
        do {
            zanim_script_frame_header *frame =
                (zanim_script_frame_header *)(script->script_data + cmd->offset);

            t += apply_script_frame(cmd, script, node, frame, t, dT);
            if (*dT > 0.0f) {
                cmd->frames++;
                cmd->offset += 16;
                if (frame->flags & 1)
                    cmd->offset += 80;
                if (frame->flags & 2)
                    cmd->offset += 80;
                if (frame->flags & 4)
                    cmd->offset += 80;
                cmd->time = 0.0f;
                if (cmd->offset >= script->script_data_size)
                    done = true;
            }
        } while (*dT > 0.0f && !done);
    }
    return done;
}

struct zanim_cmd_multiscript {
    _zanim_cmd_hdr hdr;
    unsigned short count;
    unsigned short pad;
    _zanim_object_motion_script script[1];
};

void zAnimMultiObjectMotionScriptBegin(_zanim_cmd_hdr *hdr)
{
    zanim_cmd_multiscript *cmd = (zanim_cmd_multiscript *)hdr;

    if (cmd == 0 || cmd->count <= 0)
        return;
    for (int i = 0; i < cmd->count; i++) {
        _zanim_object_motion_script *s = &cmd->script[i];

        if (s) {                    /* (tested, as SOCOM 1's is too) */
            s->offset = 0;
            s->time = 0.0f;
            s->frames = 0;
        }
    }
}

/* each node's script run on the same frame time; done when all are, with the least time left */
bool zAnimMultiObjectMotionScriptTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_multiscript *cmd = (zanim_cmd_multiscript *)hdr;

    if (cmd == 0 || cmd->count <= 0)
        return true;
    float t = *dT;
    float left = t;
    int i;
    bool done = true;

    for (i = 0; i < cmd->count; i++) {
        *dT = t;
        if (!zAnimObjectMotionScriptTick((_zanim_cmd_hdr *)&cmd->script[i], dT))
            done = false;
        if (*dT < left)
            left = *dT;
    }
    *dT = left;
    return done;
}

/* parent one node of the current anim to another (flag 1: keep its place in the world) */
struct zanim_cmd_child {
    _zanim_cmd_hdr hdr;
    unsigned short flags;
    unsigned char parent;
    unsigned char child;
};

bool zAnimObjectAddChildTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_child *cmd = (zanim_cmd_child *)hdr;
    CNode *parent = ZAnim.m_CurAnim->GetNode(cmd->parent, false);
    CNode *child = ZAnim.m_CurAnim->GetNode(cmd->child, false);

    if (parent && child) {
        CPnt3D pos(0.0f, 0.0f, 0.0f);

        if (cmd->flags & 1)
            child->TransformToWorld(pos);
        parent->AddChild(child);
        if (cmd->flags & 1) {
            CMatrix m;

            parent->BuildMTW(m);
            Vu0MatrixInverseWithUniformScale(&m, &m);
            m.Transform(&pos, 1);
            child->SetPosition(&pos);
        }
    }
    return true;
}

bool zAnimObjectDeleteChildTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_child *cmd = (zanim_cmd_child *)hdr;
    CNode *parent = ZAnim.m_CurAnim->GetNode(cmd->parent, false);
    CNode *child = ZAnim.m_CurAnim->GetNode(cmd->child, false);

    if (parent && child)
        parent->DeleteChild(child);
    return true;
}

/* whether a node of the current anim is active (mode 1) or inactive (mode 2): zanim_cmd_nodetest */

/* Mode 2 turns the flag into a bool (sltu) before testing it, as SOCOM 1 did too: a bool
 * compared with `false` keeps the conversion, where `!` and `== 0` test the bit itself (the
 * original likely compared a bool accessor's result). */
bool zAnimNodeActiveTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_nodetest *cmd = (zanim_cmd_nodetest *)hdr;
    CNode *node = ZAnim.m_CurAnim->GetNode(cmd->node, false);

    if (node) {
        if (cmd->mode == 1) {
            if (node->m_active)
                return true;
        } else if (cmd->mode == 2) {
            if ((bool)node->m_active == false)
                return true;
        }
    }
    return false;
}

bool zAnimNodeRenderedTick(_zanim_cmd_hdr *hdr, float *dT)
{
    CNode *node = ZAnim.m_CurAnim->GetNode(((zanim_cmd_nodetest *)hdr)->mode, false);

    if (node && node->Rendered(2))
        return true;
    return false;
}

/* the squared distance between two points against a value: each point an offset, an anim
 * argument and/or a node's place in the world, by flag; then <, <=, >, >=, ==, != by flag */
struct zanim_cmd_range {
    _zanim_cmd_hdr hdr;
    unsigned int flags;
    unsigned char node_a;
    unsigned char node_b;
    unsigned short pad;
    CPnt3D offset_a;
    CPnt3D offset_b;
    float range;                    /* squared */
};

/* Three things it took, each moving the whole function: the tests as `if (d2 < r) return
 * true;` falling through to one `return false` (`return d2 < r;` left eleven delay slots
 * unfilled and fourteen instructions over, all far from the tail), the argument and node
 * pointers scoped to their blocks, and the squared length as Dot(a, a) (spelt out, the a and b
 * field-address registers swap). */
bool zAnimRangeTestTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_range *cmd = (zanim_cmd_range *)hdr;
    CZAnim *anim = ZAnim.m_CurAnim;
    CPnt3D a(0.0f, 0.0f, 0.0f);
    CPnt3D b(0.0f, 0.0f, 0.0f);

    if (cmd->flags & 2)
        a.Add(&cmd->offset_a, &a);
    if (cmd->flags & 4) {
        CPnt3D *arg = anim->GetArgPnt3D();

        if (arg)
            a = a + *arg;
    }
    if (cmd->flags & 1) {
        CNode *node = ZAnim.m_CurAnim->GetNode(cmd->node_a, false);

        if (node)
            node->TransformToWorld(a);
    }
    if (cmd->flags & 0x10)
        b.Add(&cmd->offset_b, &b);
    if (cmd->flags & 0x20) {
        CPnt3D *arg = anim->GetArgPnt3D();

        if (arg)
            b = b + *arg;
    }
    if (cmd->flags & 8) {
        CNode *node = ZAnim.m_CurAnim->GetNode(cmd->node_b, false);

        if (node)
            node->TransformToWorld(b);
    }
    a = a - b;
    float d2 = Dot(a, a);
    if (cmd->flags & 0x40) {
        if (d2 < cmd->range)
            return true;
    } else if (cmd->flags & 0x80) {
        if (d2 <= cmd->range)
            return true;
    } else if (cmd->flags & 0x100) {
        if (d2 > cmd->range)
            return true;
    } else if (cmd->flags & 0x200) {
        if (d2 >= cmd->range)
            return true;
    } else if (cmd->flags & 0x400) {
        if (d2 == cmd->range)
            return true;
    } else if (cmd->flags & 0x800) {
        if (d2 != cmd->range)
            return true;
    }
    return false;
}

/* the current anim's health against a bound (flag 1: a range) */
struct zanim_cmd_health {
    _zanim_cmd_hdr hdr;
    unsigned int flags;
    float lo;
    float hi;
};

bool zAnimHealthTestTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_health *cmd = (zanim_cmd_health *)hdr;
    float health = ZAnim.m_CurAnim->GetHealth();

    if (cmd->flags & 1) {
        if (health >= cmd->lo && health <= cmd->hi)
            return true;
    } else if (health <= cmd->lo) {
        return true;
    }
    return false;
}

/* the level of detail against a level: ==, <, <=, >, >= by flag */
struct zanim_cmd_lod {
    _zanim_cmd_hdr hdr;
    unsigned char flags;
    unsigned char level;
};

/* the command's tests on a level of detail (ours: the tick's body is an inline's -- its `return
 * false` an assignment falling into the inline's end, so the last test's branch keeps a nop and
 * the false a block of its own, then a pad, where written in the tick MW moves the false into the
 * delay slot, 8 bytes short); the enum compared with the byte as it is, no casts */
static inline bool LodTest(zanim_cmd_lod *cmd, LOD lod)
{
    if (cmd->flags & 1)
        return lod == cmd->level;
    if (cmd->flags & 2)
        return lod < cmd->level;
    if (cmd->flags & 4)
        return lod <= cmd->level;
    if (cmd->flags & 8)
        return lod > cmd->level;
    if (cmd->flags & 0x10)
        return lod >= cmd->level;
    return false;
}

bool zAnimLODTestTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_lod *cmd = (zanim_cmd_lod *)hdr;

    return LodTest(cmd, ZAnim.m_Lod);
}

/* call an anim by its call-anim reference, unless it is still running from the last call */
struct zanim_cmd_callanim {
    _zanim_cmd_hdr hdr;
    unsigned short flags;           /* 0x200: wait for the call to finish */
    unsigned char local;
    unsigned char index;
    unsigned char node_arg;         /* 0x8: flag 2 */
    unsigned char node_arg2;        /* 0x9: flag 4 */
    unsigned char pos_node;         /* 0xA: flag 8 */
    unsigned char dir_node;         /* 0xB: flag 0x80 */
    unsigned short pos;             /* 0xC: the point's offset in the record */
    unsigned short dir;             /* 0xE: a direction's */
    unsigned short vel;             /* 0x10: a velocity's: value, then random extent (flag 0x400) */
    unsigned char vel_node;         /* 0x12 */
};

/* CALL_ANIMATION's begin: the call's arguments gathered -- the anim's own copied (flag 1), two nodes
 * (2, 4), a point through a node and an offset (8, 0x10, 0x20), a direction through a node (0x40, 0x80),
 * a velocity, heading and pitch and speed with a random part (0x400), through a node -- and the
 * referenced anim started with them (SOCOM II's; unwritten before the engine core's round 27).
 * OPEN, 24 instructions, the target's size (0x714), frame slots only: the arg-copy walk's iterator
 * temporaries sit a pass too deep. The target makes the postfix's copy in pass 0 (468), the begin's inner
 * (464), each insert's pair (460 / 456 ...) and the end's inner (452) in pass 1; include/list's wrapper
 * iterator makes the postfix's copy in pass 1 and the begin's and end's inner in pass 2, below every
 * insert (416, 412). The list's base iterators are too shallow (0x6FC). The named element locals keep
 * the push_backs' slots (504-484); the constructors are called (zanim_anim.cpp's copies: this unit
 * defines ZANIM_ARG_CTORS_CALLED); r and r2 locals give the pitch's and the speed's float registers. */
void zAnimCallAnimBegin(_zanim_cmd_hdr *hdr)
{
    CZAnim *anim = ZAnim.m_CurAnim;
    zanim_cmd_callanim *cmd = (zanim_cmd_callanim *)hdr;
    CZAnimArgList args;
    _zanim_call_anim_ref *ref;
    int count = 0;

    ref = anim->GetCallAnimRef(cmd->index, cmd->local);
    if (ref && ref->base_anim) {
        if (cmd->flags & 1) {
            if (anim->m_arg_list) {
                CZAnimArgList::iterator it;

                for (it = anim->m_arg_list->begin(); it != anim->m_arg_list->end(); it++) {
                    CZAnimArg *arg = (*it)->Copy();

                    args.push_back(arg);
                    count++;
                }
            }
        }
        if (cmd->flags & 2) {
            CNode *node = anim->GetNode(cmd->node_arg, false);

            if (node) {
                CZAnimArg *arg = new CZAnimArgNode((CZAnimArg::TYPE)2, node);

                args.push_back(arg);
                count++;
            }
        }
        if (cmd->flags & 4) {
            CNode *node = anim->GetNode(cmd->node_arg2, false);

            if (node) {
                CZAnimArg *arg = new CZAnimArgNode(CZAnimArg::TYPE_NODE, node);

                args.push_back(arg);
                count++;
            }
        }
        CPnt3D pos(0.0f, 0.0f, 0.0f);
        bool placed = false;

        if (cmd->flags & 8) {
            CNode *node = anim->GetNode(cmd->pos_node, false);

            if (node) {
                if ((cmd->flags & 0x10) && cmd->pos > 0)
                    pos = *(CPnt3D *)((char *)cmd + cmd->pos);
                node->TransformToWorld(pos);
                placed = true;
            }
        }
        if (cmd->flags & 0x20) {
            if (cmd->pos > 0) {
                pos.Add((CPnt3D *)((char *)cmd + cmd->pos), &pos);
                placed = true;
            }
        }
        if (placed) {
            CZAnimArg *arg = new CZAnimArgPnt3D(CZAnimArg::TYPE_PNT3D, &pos);

            args.push_back(arg);
            count++;
        }
        if (cmd->flags & 0x40) {
            if (cmd->dir > 0) {
                CPnt3D dir = *(CPnt3D *)((char *)cmd + cmd->dir);

                if (cmd->flags & 0x80) {
                    CNode *node = anim->GetNode(cmd->dir_node, false);

                    if (node) {
                        CMatrix mtw;

                        node->BuildMTW(mtw);
                        TransformVectors(&mtw, &dir, &dir, 1);
                    }
                }
                CZAnimArg *arg = new CZAnimArgPnt3D((CZAnimArg::TYPE)7, &dir);

                args.push_back(arg);
                count++;
            }
        }
        if (cmd->vel > 0) {
            float *v = (float *)((char *)cmd + cmd->vel);
            CPnt3D vel;

            if (cmd->flags & 0x400) {
                float heading = v[0] + v[3] * (rand() * 4.656613e-10f);
                float r = rand() * 4.656613e-10f;
                float pitch = v[1] + v[4] * r;
                float r2 = rand() * 4.656613e-10f;
                float speed = v[2] + v[5] * r2;
                CPnt3D d;

                zAnimHeadingToDir(&d, heading, pitch);
                vel = d * speed;
            } else
                vel = *(CPnt3D *)v;
            if (cmd->vel_node > 0) {
                CNode *node = anim->GetNode(cmd->vel_node, false);

                if (node) {
                    CMatrix mtw;

                    node->BuildMTW(mtw);
                    TransformVectors(&mtw, &vel, &vel, 1);
                }
            }
            CZAnimArg *arg = new CZAnimArgPnt3D((CZAnimArg::TYPE)6, &vel);

            args.push_back(arg);
            count++;
        }
        if (count > 0)
            ref->executing_anim = ref->base_anim->ActivateArg(count, 10, &args, 0);
        else
            ref->executing_anim = ref->base_anim->Activate(0);
        if (cmd->flags & 0x100)
            ref->stop_on_exit = 1;
        else
            ref->stop_on_exit = 0;
    }
}

bool zAnimCallAnimTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_callanim *cmd = (zanim_cmd_callanim *)hdr;
    CZAnim *anim = ZAnim.m_CurAnim;

    if (cmd->flags & 0x200) {
        _zanim_call_anim_ref *ref = anim->GetCallAnimRef(cmd->index, cmd->local);
        if (ref && ref->executing_anim && ref->executing_anim->Running())
            return false;
    }
    return true;
}

/* pause the current anim (index 0) or a called one */
bool zAnimPauseAnimTick(_zanim_cmd_hdr *hdr, float *dT)
{
    int index = ((zanim_cmd_sequence *)hdr)->name;
    CZAnim *anim = ZAnim.m_CurAnim;

    if (!index) {
        func_00270BE0(anim, 0);
    } else {
        _zanim_call_anim_ref *ref = anim->GetCallAnimRef(index);
        if (ref) {
            if (ref->executing_anim) {
                if (ref->executing_anim->Running())
                    func_00270BE0(ref->executing_anim, 0);
            } else if (ref->base_anim && ref->base_anim->Running()) {
                func_00270BE0(ref->base_anim, 0);
            }
        }
    }
    return true;
}

/* resume a called anim */
bool zAnimResumeAnimTick(_zanim_cmd_hdr *hdr, float *dT)
{
    _zanim_call_anim_ref *ref = ZAnim.m_CurAnim->GetCallAnimRef(((zanim_cmd_sequence *)hdr)->name);

    if (ref) {
        if (ref->executing_anim) {
            if (ref->executing_anim->Running())
                func_002709B0(ref->executing_anim, 0);
        } else if (ref->base_anim && ref->base_anim->Running()) {
            func_002709B0(ref->base_anim, 0);
        }
    }
    return true;
}

/* mark the current anim (index 0) or a called one invalid */
bool zAnimInvalidateAnimTick(_zanim_cmd_hdr *hdr, float *dT)
{
    int index = ((zanim_cmd_sequence *)hdr)->name;
    CZAnim *anim = ZAnim.m_CurAnim;

    if (!index) {
        anim->m_invalid = 1;
    } else {
        _zanim_call_anim_ref *ref = anim->GetCallAnimRef(index);
        if (ref && ref->base_anim)
            ref->base_anim->m_invalid = 1;
    }
    return true;
}

/* repeat the sequence: until a loop count (flag 1, -1 for ever) or a time (flag 2) is reached */
struct zanim_cmd_loop {
    _zanim_cmd_hdr hdr;
    unsigned int flags;
    union {
        int count;
        float time;
    };
};

bool zAnimLoopTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_loop *cmd = (zanim_cmd_loop *)hdr;

    ZAnim.m_CurSeq->loop_counter++;
    ZAnim.m_CurSeq->loop_timer += *dT + ZAnim.m_CurSeq->seq_timer;
    if (cmd->flags & 1) {
        if (cmd->count != -1 && cmd->count == ZAnim.m_CurSeq->loop_counter)
            return true;
    } else if (cmd->flags & 2) {
        if (!(cmd->time < 0.0f) && !(ZAnim.m_CurSeq->loop_timer < cmd->time))
            return true;
    }
    ZAnim.SeqSetState(3);
    return false;
}

/* wait: for a time on one of three clocks (flag 8: 4 the anim's, 2 the sequence's, else the
 * command's), and/or for a number of passes (flag 0x10); flag 0x20 draws the time from a
 * range when the wait begins */
struct zanim_cmd_wait {
    _zanim_cmd_hdr hdr;
    unsigned short flags;
    unsigned short count;
    float value[4];                 /* the time, then the pass limit (an int) or the range */
};

void zAnimWaitBegin(_zanim_cmd_hdr *hdr)
{
    zanim_cmd_wait *cmd = (zanim_cmd_wait *)hdr;

    if (cmd->flags & 0x10)
        cmd->count = 0;
    if (cmd->flags & 0x20) {
        int i = (cmd->flags & 0x10) ? 2 : 1;
        float r = rand() * 4.656613e-10f;
        cmd->value[0] = cmd->value[i] + cmd->value[i + 1] * r;
    }
}

bool zAnimWaitTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_wait *cmd = (zanim_cmd_wait *)hdr;
    bool done = true;

    if (cmd->flags & 8) {
        float t;
        if (cmd->flags & 4)
            t = ZAnim.m_CurAnim->m_timer;
        else if (cmd->flags & 2)
            t = ZAnim.m_CurSeq->seq_timer;
        else
            t = ZAnim.m_CurSeq->cmd_timer;
        if (!(t + *dT <= cmd->value[0])) {
            float left = cmd->value[0] - t;
            if (left < 0.0f)
                left = 0.0f;
            done = true;
            *dT -= left;
        } else {
            *dT = 0.0f;
            done = false;
        }
    }
    if (cmd->flags & 0x10) {
        cmd->count++;
        if (done) {
            if (cmd->count <= ((int *)cmd->value)[(cmd->flags & 8) != 0])
                done = false;
        }
    }
    return done;
}

/* a command that fails: the sequence stops here */
bool zAnimFailTick(_zanim_cmd_hdr *hdr, float *dT)
{
    return false;
}

/* for each child of a node (SOCOM II): the begin marks the first pass, each pass steps to the
 * next child and leaves past the matching end_for_children when there is none */
struct zanim_cmd_forchildren {
    _zanim_cmd_hdr hdr;
    unsigned char parent;           /* the node whose children are walked */
    unsigned char node;             /* the node reference that walks them */
    unsigned char index;            /* the child it is on */
    unsigned char first : 1;
    unsigned short end;             /* past the matching END_FOR_CHILDREN */
};

/* back to the FOR_CHILDREN, which steps on */
struct zanim_cmd_endfor {
    _zanim_cmd_hdr hdr;
    unsigned short pad;
    unsigned short target;
};

/* a pass's step: on from the child the reference holds (while it is still the parent's), to the
 * next in a copy of the parent's children, into the reference -- 0 past the last */
extern "C" CNode *func_0025E3F0(zanim_cmd_forchildren *cmd, CZAnim *anim)
{
    CNode *child;

    if (cmd->first) {
        cmd->index = 0;
        cmd->first = 0;
    } else {
        CNode *parent = anim->GetNode(cmd->parent, false);
        CNode *cur = anim->GetNodeRef(cmd->node)->node_ptr;

        if (cur && parent->FindChild(cur, false))
            cmd->index++;
    }
    child = 0;
    CNode *parent = anim->GetNode(cmd->parent, false);

    if (parent) {
        zdb::CNodeVector children = parent->m_child;

        if (cmd->index < children.size())
            child = children.at(cmd->index);
    }
    anim->GetNodeRef(cmd->node)->node_ptr = child;
    return child;
}

extern "C" bool func_0025E2D0(_zanim_cmd_hdr *hdr, float *dT)
{
    ZAnim.CmdSet(((zanim_cmd_endfor *)hdr)->target);
    zanim_cmd_forchildren *cmd = (zanim_cmd_forchildren *)ZAnim.CmdHdr();
    CZAnim *anim = ZAnim.m_CurAnim;
    func_0025E3F0(cmd, anim);
    if (!anim->GetNode(cmd->node, false))
        ZAnim.CmdSet(cmd->end);
    return true;
}

extern "C" bool func_0025E360(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_forchildren *cmd = (zanim_cmd_forchildren *)hdr;
    CZAnim *anim = ZAnim.m_CurAnim;

    func_0025E3F0(cmd, anim);
    if (!anim->GetNode(cmd->node, false))
        ZAnim.CmdSet(cmd->end);
    return true;
}

extern "C" void func_0025E3D0(_zanim_cmd_hdr *hdr)
{
    ((zanim_cmd_forchildren *)hdr)->first = 1;
}

/* stop a called anim (flag 1: at once) */
struct zanim_cmd_stopanim {
    _zanim_cmd_hdr hdr;
    unsigned char index;
    unsigned char flags;
};

bool zAnimStopAnimTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_stopanim *cmd = (zanim_cmd_stopanim *)hdr;
    _zanim_call_anim_ref *ref = ZAnim.m_CurAnim->GetCallAnimRef(cmd->index);
    bool now = false;

    if ((cmd->flags & 1) == 1)
        now = true;
    if (ref) {
        if (ref->executing_anim) {
            if (ref->executing_anim->Running())
                func_002707C0(ref->executing_anim, now);
            ref->executing_anim = 0;
        } else if (ref->base_anim && ref->base_anim->Running()) {
            func_002707C0(ref->base_anim, now);
        }
    }
    return true;
}

/* an expression's operator token (a byte enum: copied with lb, compared zero-extended; the
 * names are ours) */
enum ZANIM_EXPR_OP {
    EXPR_NONE,
    EXPR_NOT,
    EXPR_AND,
    EXPR_OR,
    EXPR_OPEN,
    EXPR_CLOSE
};

struct zanim_cmd_expr_op {
    _zanim_cmd_hdr hdr;
    ZANIM_EXPR_OP op;
};

/* a binary operator applied (1, not, takes the right side alone) */
static inline bool ExprApply(ZANIM_EXPR_OP op, bool a, bool b)
{
    if (op) {
        switch (op) {
        case EXPR_NOT:
            return !b;
        case EXPR_AND:
            return a && b;
        case EXPR_OR:
            return a || b;
        }
    }
    return false;
}

/* An expression after a command: its tests are commands run as they come, joined by operator
 * tokens and brackets (a nested call each). It ends at the first test with nothing to join it,
 * which is left as the next command, or at a closing bracket. CmdHdr's ternary assigned to a
 * local declared before compiles the if-assign way (zero in the delay slot, then the load);
 * used straight in an expression, or initialising, it branches over the zero. */
bool CZAnimExpression::ProcExpr(float *dT)
{
    _zanim_cmd_hdr *start = ZAnim.CmdHdr();
    ZANIM_EXPR_OP op = EXPR_NONE;
    bool negate = false;
    bool have = false;
    bool result;

    for (;;) {
        _zanim_cmd_hdr *h;

        h = ZAnim.CmdHdr();
        if (h->data_type != ZAnim.m_cmd_ExprOperator.data_type) {
            if (op != EXPR_NONE) {
                bool r = ZAnim.CmdTick(dT);

                if (negate) {
                    negate = false;
                    r = !r;
                }
                result = ExprApply(op, result, r);
                have = true;
                op = EXPR_NONE;
            } else if (!have) {
                result = ZAnim.CmdTick(dT);
                have = true;
                if (negate) {
                    negate = false;
                    result = !result;
                }
            } else {
                ZAnim.m_CurSeq->cmd_pc = (char *)start;
                return result;
            }
        } else {
            ZANIM_EXPR_OP token = ((zanim_cmd_expr_op *)ZAnim.CmdHdr())->op;

            if (token == EXPR_OPEN) {
                ZAnim.CmdNext();
                bool r = ProcExpr(dT);

                if (negate) {
                    negate = false;
                    r = !r;
                }
                if (!have) {
                    result = r;
                    have = true;
                } else {
                    result = ExprApply(op, result, r);
                    have = true;
                    op = EXPR_NONE;
                }
            } else if (token == EXPR_CLOSE)
                return result;
            else if (token == EXPR_NOT)
                negate = true;
            else
                op = token;
        }
        start = ZAnim.CmdHdr();
        ZAnim.CmdNext();
    }
}

/* if, elseif, else and endif carry their nesting level */
struct zanim_cmd_if {
    _zanim_cmd_hdr hdr;
    unsigned char level;
};

static inline int NestLevelOf(_zanim_cmd_hdr *hdr)
{
    return ((zanim_cmd_if *)hdr)->level;
}

/* an if: its expression follows the record; false skips to the matching else, elseif (whose
 * expression is tried in turn) or endif. Byte-exact since the engine core's round 27 (8 bytes long
 * since round 4). CmdHdr's ternary ASSIGNED to a declared local gives the if-assign read (the zero in
 * the delay slot) for the three type comparisons and the level -- m_CurSeq shared, as a common
 * subexpression, in a0 -- written as a comma in each `||` operand; the two later reads initialise a
 * local of their own, the branch-over read with the command's type loaded after the diamond; straight
 * in the comparison MW loads the m_cmd_* first. `done` is set inside the failed test (`move s0,zero`
 * in the bnez's delay slot). */
bool zAnimIfTick(_zanim_cmd_hdr *hdr, float *dT)
{
    bool found;

    func_002681C0(&ZAnim, 1);
    found = false;
    do {
        ZAnim.CmdNext(8);
        if (!CZAnimExpression::ProcExpr(dT)) {
            bool done = false;

            do {
                ZAnim.CmdNext();
                if (!ZAnim.CmdValid()) {
                    done = true;
                } else {
                    _zanim_cmd_hdr *h;

                    if ((h = ZAnim.CmdHdr(), h->data_type == ZAnim.m_cmd_else.data_type) ||
                        (h = ZAnim.CmdHdr(), h->data_type == ZAnim.m_cmd_elseif.data_type) ||
                        (h = ZAnim.CmdHdr(), h->data_type == ZAnim.m_cmd_endif.data_type)) {
                        h = ZAnim.CmdHdr();
                        int level = NestLevelOf(h);
                        if (level == func_002681C0(&ZAnim, 0)) {
                            done = true;
                            int t = ZAnim.CmdHdr()->data_type;

                            if (t == ZAnim.m_cmd_endif.data_type)
                                func_002681C0(&ZAnim, -1);
                        }
                    }
                }
            } while (!done);
            int t = ZAnim.CmdHdr()->data_type;

            if (t != ZAnim.m_cmd_elseif.data_type)
                found = true;
        } else {
            found = true;
        }
    } while (!found);
    return true;
}

bool zAnimEndIfTick(_zanim_cmd_hdr *hdr, float *dT)
{
    func_002681C0(&ZAnim, -1);
    return true;
}

/* past the matching endif (the end of a taken branch) */
bool zAnimGoToEndIf(_zanim_cmd_hdr *hdr, float *dT)
{
    bool done = false;

    do {
        ZAnim.CmdNext();
        if (!ZAnim.CmdValid()) {
            done = true;
        } else {
            int type = ZAnim.CmdHdr()->data_type;
            if (type == ZAnim.m_cmd_endif.data_type) {
                int level = NestLevelOf(ZAnim.CmdHdr());
                if (level == func_002681C0(&ZAnim, 0)) {
                    done = true;
                    func_002681C0(&ZAnim, -1);
                }
            }
        }
    } while (!done);
    return true;
}

/* out of a while loop: past its endwhile, closing the ifs on the way */
bool zAnimBreakTick(_zanim_cmd_hdr *hdr, float *dT)
{
    for (;;) {
        ZAnim.CmdNext();
        if (ZAnim.CmdValid()) {
            int type = ZAnim.CmdHdr()->data_type;
            if (type == ZAnim.m_cmd_endif.data_type) {
                int level = NestLevelOf(ZAnim.CmdHdr());
                if (level == func_002681C0(&ZAnim, 0))
                    func_002681C0(&ZAnim, -1);
            }
        }
        if (!ZAnim.CmdValid())
            break;
        int type = ZAnim.CmdHdr()->data_type;
        if (type == ZAnim.m_cmd_endwhile.data_type)
            break;
    }
    return true;
}

bool zAnimWhileTick(_zanim_cmd_hdr *hdr, float *dT)
{
    zanim_cmd_while *cmd = (zanim_cmd_while *)hdr;

    if (!(cmd->done & 1)) {
        ZAnim.CmdNext(sizeof(zanim_cmd_while));
        if (!CZAnimExpression::ProcExpr(dT))
            ZAnim.CmdSet(cmd->target);
    }
    return true;
}

bool zAnimEndWhileTick(_zanim_cmd_hdr *hdr, float *dT)
{
    ZAnim.CmdSet(((zanim_cmd_endwhile *)hdr)->target);
    return false;
}

bool zAnimRandomWeightTick(_zanim_cmd_hdr *hdr, float *dT)
{
    return rand() * 4.656613e-10f <= ((zanim_cmd_weight *)hdr)->weight;
}

bool zAnimCallSequenceTick(_zanim_cmd_hdr *hdr, float *dT)
{
    ZAnim.ActivateSequence(ZAnim.m_CurAnim->GetName(((zanim_cmd_sequence *)hdr)->name));
    return true;
}

bool zAnimStopSequenceTick(_zanim_cmd_hdr *hdr, float *dT)
{
    ZAnim.StopSequence(ZAnim.m_CurAnim->GetName(((zanim_cmd_sequence *)hdr)->name));
    return true;
}

/* The unit inlines to depth 8, not the flags' 5, as seal_ai.cpp does for CSealUnit::GetTop's copy (a pragma
 * acts through its state at the unit's end): zdb::CNode::GetBBox's out-of-line copy 0x262550, the
 * self-recursive inline, holds seven self-copies and then a call, README "Level 6, or 8?" -- every other
 * function of the unit compiles the same (objcmp against the unit without it: GetBBox alone differs). */
#pragma inline_depth(8)
