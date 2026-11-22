/* The HUD's map (CZNewHudMap) and its clipping circle, as far as the map's own small functions and
 * the map items' Ticks reach into them. SOCOM 1's DWARF layout to the matrix, 4 lower (C2D's);
 * after it SOCOM II's order (see hud_newhudmap.cpp). The header's name is ours. */
#ifndef HUD_NEWHUDMAP_H
#define HUD_NEWHUDMAP_H

#include "../../gamez/ztwod/ztwod.h"
#include "hud_mapitem.h"
#include "hud_missioncams.h"   /* MENU_STATE */

class CZSealBody;

namespace zdb {
class CWorld;

/* the map's clipping circle (zdb's: SOCOM 1's symbol table and SOCOM II's call to its clipper,
 * CircleSegmentClip__Q23zdb11CCircleClip..., int_circleclip.cpp) */
class CCircleClip {
public:
    CCircleClip() : m_Cx(0), m_Cy(0), m_Radius(0) {}
    ~CCircleClip() {}
    /* the circle placed at once: its centre and radius computed before any is stored (the name
     * is ours) */
    void Set(float cx, float cy, float radius)
    {
        m_Cx = cx;
        m_Cy = cy;
        m_Radius = radius;
    }
    /* a segment clipped to the circle: the points, colours and UVs out and in (int_circleclip.cpp's,
     * 0x2DF160; CZLineMap::Clip's call) */
    int CircleSegmentClip(CPnt4D *in, CPnt4D *out, CPnt4D *a, CPnt4D *b, CPnt4D *in_c, CPnt4D *out_c,
                          CPnt4D *a_c, CPnt4D *b_c, CPnt4D *in_t, CPnt4D *out_t, CPnt4D *a_t,
                          CPnt4D *b_t);

    float m_Cx;   // 0x0
    float m_Cy;   // 0x4
    float m_rCx;   // 0x8
    float m_rCy;   // 0xc
    float m_Radius;   // 0x10
};
}

/* the map's objective list (hud_objectives.cpp defines the class): a stand-in, as far as the map
 * reaches into it -- a C2D (SOCOM 1's DWARF), so the map draws it through its table (`lw t9,236`:
 * the list at 0xE0, its vptr at 0xC), 0x730 bytes (its last member a byte at 0x72C, the class
 * 16-aligned). IsPlayingAnimation is called on the list (a0 its address), as SOCOM 1's. The
 * destructor declared, not defined: implicit, a unit including this would emit a copy of it */
class CMissionObjectiveCam;

class CZObjectiveList : public C2D {
public:
    CZObjectiveList();
    virtual void Draw(zdb::CCamera *cam);
#if Z_PORT   /* the class's own Tick (its vtable's slot 12): the map's HudTick calls it through the table (jalr); without it
               declared clang devirtualises the member's call to C2D's empty inline one */
    virtual void Tick(float dT);
#endif
    void Init();
    bool IsPlayingAnimation();
    void SelectObjective();
    void PreviousObjective();
    void NextObjective();
    CMissionObjectiveCam *GetCurrentObjective() const;
    void MissionEndCleanup();
    void RefreshList();
    /* the objectives let go (the vector kept with false) and the camera the list holds on to */
    void FreeList(bool wipe_vector);
    CMissionObjectiveCam *GetCurrentObjectiveRetainer() const;

    /* hud_objectives.cpp's members (SOCOM 1's names): the map's destructor inlines the list's
     * implicit one, which destroys them */
    std::vector<C2DString *> m_objectivenames;   // 0x18
    std::vector<C2DBitmap *> m_objectivecompletedbitmap;   // 0x24
    std::vector<bool> m_vecSelectable;   // 0x30
    C2DString m_heading;   // 0x3c
    C2DString m_strMapHeading;   // 0xd4
    C2DBitmap m_textbackground;   // 0x170
    C2DBitmap m_mapbackground;   // 0x1f0
    C2DBitmap m_backgrounddivider;   // 0x270
    C2DString m_strAnalogL;   // 0x2f0
    C2DString m_strAnalogR;   // 0x388
    C2DString m_strCircleLabel;   // 0x420
    C2DString m_strSquareLabel;   // 0x4b8
    C2DString m_strTriLabel;   // 0x550
    C2DString m_strXLabel;   // 0x5e8
    C2DString m_arrAnchorStrings[1];   // 0x680
    int m_selected_objective;   // 0x718
    CMissionObjectiveCam *m_cur_selected_objective;   // 0x71c
    zdb::CTexHandle *m_backgroundtex;   // 0x720
    zdb::CTexHandle *m_checkboxtex;   // 0x724
    zdb::CTexHandle *m_checktex;   // 0x728
    unsigned char m_increment;   // 0x72c
};

class CHUD;
class CSnd;

class CZClaymoreMapItem;
class CZMPBombMapItem;
class CZProjectile;

/* the full-screen map's four scroll permissions, screen up/left/right/down (SOCOM 1's DWARF; all
 * false to start) */
class CScrollBools {
public:
    CScrollBools() : _bUp(false), _bLeft(false), _bRight(false), _bDown(false) {}

    bool _bUp;   // 0x0
    bool _bLeft;   // 0x1
    bool _bRight;   // 0x2
    bool _bDown;   // 0x3
};

class CZNewHudMap : public C2D {
public:
    CZNewHudMap();
    /* declared, not defined here: its draft (0x20BA00) inlines the real objective list's destructor,
     * which the stand-in above cannot give -- defined, the unit's implicit copy would replace it */
    virtual ~CZNewHudMap();
    virtual void Draw(zdb::CCamera *cam);
    void PostDrawItems(const std::list<CZMapItem *>::iterator &first, zdb::CCamera *cam);
    CPnt3D MapPoint(const CPnt3D *p) const;
    CZClaymoreMapItem *FindClaymoreItem(CZProjectile *projectile);
    CZMPBombMapItem *FindMPBombItem();
    void UpdateMPBomb();
    void UpdateExplosives();
    float CalcDrawPos(float y) const;
    void SetWorldWidth(float width);
    void SetMapScreenPos(float x1, float y1, float x2, float y2);
    void ReInit();
    CZMapItem *RemoveItem(CZMapItem *item);
    void UninitMap();
    void InitMap(zdb::CWorld *world);
    float GetZoomOut() const;
    void FrameObjective();
    void SwitchToCompassMap();
    /* to full screen (SOCOM 1's; 0x20A780) */
    void SwitchMapToFullScreen();
    /* the map's tick (SOCOM 1's; 0x209AE0, CHUD::Tick's call) and the compass map's pad, inline in it */
    void HudTick(class CPad *pad, float dT);
    void AddItem(CZMapItem *item);
    void TickCompassMap(class CPad *pad, enum MENU_STATE menustate);
    /* the full-screen map's pad: closed, objectives stepped, selected or framed, the map centred
     * on the viewer, scrolled and zoomed, the legend shown while R2 is held (SOCOM 1's; 0x209EE0) */
    void TickFullScreenMap(CPad *pad, enum MENU_STATE menustate);
    /* the full-screen map scrolled by the stick (SOCOM 1's; 0x20A120) */
    void HandleScrolling(float fStickX, float fStickY);
    /* which ways the full-screen map may scroll (SOCOM 1's; 0x20AAC0) */
    CScrollBools GetScrollPermissions() const;
    /* the full-screen map's arrows pulsed and grid lines grown in (SOCOM 1's; 0x209350) */
    void TickFullScreenAnims(float dT) const;
    /* the bounds the full-screen map scrolls inside (an inline; the name ours) */
    const CBBox *GetScrollBounds() const;
    void CalcNewMatrix();
    /* the world window, its centre and width (no narrower than the minimum) at once: the width's
     * setter passes the centre back in, read before the clamp (the name is ours) */
    void SetWorldView(float cx, float cy, float width);

    std::list<CZMapItem *> m_itemlist;   // 0x18
    CZSealBody *m_viewer;   // 0x24
    float m_screenx1;   // 0x28
    float m_screeny1;   // 0x2c
    float m_screenx2;   // 0x30
    float m_screeny2;   // 0x34
    CPnt3D m_world1;   // 0x38
    CPnt3D m_world2;   // 0x44
    CPnt3D m_world3;   // 0x50
    CPnt3D m_world4;   // 0x5c
    float m_screencenterx;   // 0x68
    float m_screencentery;   // 0x6c
    float m_width;   // 0x70
    float m_worldcenterx;   // 0x74
    float m_worldcentery;   // 0x78
    float m_scale;   // 0x7c
    float m_radar_distance;   // 0x80
    CMatrix m_matrix;   // 0x90
    zdb::CCircleClip *m_circleclipper;   // 0xd0
    float m_centerx;   // 0xd4
    float m_centerz;   // 0xd8
    bool m_isFullScreen;   // 0xdc
    MENU_STATE m_oldmenustate;   // 0xdd (SOCOM 1's: a byte enum, read with lb)
    unsigned char _de[0xe0 - 0xde];
    CZObjectiveList m_objectivelist;   // 0xe0 (SOCOM 1's, at 0x4d0)
    CHUD *m_parent;   // 0x810 (SOCOM 1's last three, after the list as there)
    CSnd *m_zoominsound;   // 0x814
    CSnd *m_zoomoutsound;   // 0x818
    CSnd *m_socom2_81c;   // 0x81c: SOCOM II's three sounds, zeroed by the constructor -- the
                          // full-screen map's close and select (TickFullScreenMap 0x209EE0)
    CSnd *m_socom2_820;   // 0x820: the previous objective's
    CSnd *m_socom2_824;   // 0x824: the next objective's
    unsigned char _828[0x830 - 0x828];
};   // 0x830 bytes (CHUD's constructor news it)

#endif
