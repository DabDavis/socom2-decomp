/* zui_skb.cpp -- the soft keyboard: SOCOM 1's unit (its symbol table's @unnamed@zui_skb_cpp@ names
 * CSkbKey, CSkbKeyProps, CSkbGrid, CBmpWithNode and CSoftKeyboard), OVL1 0x38B180-0x39039F: the
 * keyboards' keys, their props map and the grid, then the template tail (the key map's tree, the
 * grid's vectors) closed by CBmpWithNode's this-adjusting destructor thunk at 0x390390, as SOCOM
 * 1's unit ends on @128@__dt__...CBmpWithNodeFv. SOCOM II moved the keyboard's rdr parsing, its
 * input and its drawing into the units after it (0x3903A0 on: the Korean input rules, the look's
 * parser 0x3963F0, CSkbKeyProps' destructor 0x394370), and its classes into a header they share
 * (zui_skb.h, which says why). Its static initialiser is 0x403730 (the keyboards' vector). Defined
 * in reverse of their image order (-inline deferred).
 *
 * The statics are SOCOM 1's names (its symbol table: g_iSkbGridPosX/Y, g_pActiveSkb, g_arrSkbs),
 * at SOCOM II's addresses (data.txt), still in the unit's unnamed namespace: no other unit
 * addresses them. */

/* (this file's end: THE LEVEL) */
#define __MSL_POD_DTOR_ARGS
#include <map>
#include <string.h>
#include <algorithm>
#include "zui_2d.h"
#include "../zsys/zsys.h"
#include "../znode/znode.h"
#include "zui_skb.h"

/* (the units after this one, by address: an rdr array's count, 0 for anything else or none; the
 * keyboards' shared bitmaps prepared with a callback; three more of their invalidations) */
unsigned int SkbRdrCount(_zrdr *rdr);
void SkbForgetDisplay();
extern "C" {
void func_00398FC0(zdb::CNode *node, zdb::CTextureRelocMgr *mgr);
void func_003997F0();
void func_0039AD10();
}
/* the keyboards' shared display built with the key units' callback (zui_skbview.cpp's, 0x3958D0) */
void SkbPrepDisplay(zdb::CNode *parent, zdb::CTextureRelocMgr *mgr, C2DFont *font,
                    void (*prep)(zdb::CNode *node, zdb::CTextureRelocMgr *mgr));

namespace {

/* the cursor's grid position (SOCOM 1's g_iSkbGridPosX/Y) and the keyboard showing (its
 * g_pActiveSkb) */
int g_iSkbGridPosX;
int g_iSkbGridPosY;
CSoftKeyboard *g_pActiveSkb;
/* the showing keyboard's IgnoreUnchangedString, copied when it is shown (the name ours) */
bool g_bIgnoreUnchanged;

/* the keyboards, as CreateSoftKeyboard makes them (SOCOM 1's g_arrSkbs) */
std::vector<CSoftKeyboard *> g_arrSkbs;

CSkbKey StrToSkbKey(const char *s);
void CreateSoftKeyboard(_zrdr *rdr);

/* the key an rdr item names: a key name, or a code (ours) */
inline CSkbKey SkbItemKey(_zrdr *item)
{
    return item->Type() == 3 ? StrToSkbKey(item->String()) : CSkbKey(0, item->Integer());
}

/* (a modelling device, the weapons' late-folding guard, vis_ripple.cpp's RipFlag: CreateSoftKeyboard's note) */
struct SkbFlag {
    int m_on;
};

/* the grid grown to hold (x, y) and the key set there (ours) */
inline void SkbSetGridKey(CSoftKeyboard *skb, int x, int y, const CSkbKey &key, SkbFlag &f)
{
    if (skb->m_grid.size() <= y)
        skb->m_grid.resize(y + 1);
    if (skb->m_grid[y].size() <= x)
        skb->m_grid[y].resize(x + 1);
    CSkbKey &d = skb->m_grid[y][x];
    const unsigned char *pp;
    SkbFlag &rf = f;

    if (rf.m_on)
        pp = &key.m_urow;
    d.m_urow = *pp;
    d.m_scode = key.m_scode;
}

/* a keyboard deleted (as a function object, std::for_each's) */
struct DeleteSkb {
    DeleteSkb() {}
    void operator()(CSoftKeyboard *skb) { delete skb; }
};

}

/* the key under the cursor (SOCOM 1's GetCurKey: the grid positions are loaded first, as an
 * inline's arguments) */
inline const CSkbKey &CSoftKeyboard::GetCurKey() const
{
    return m_grid.GetSkbKey(g_iSkbGridPosX, g_iSkbGridPosY);
}


/* every keyboard's display invalidated, none showing (SOCOM 1's; CGameMenu::Clear calls it) */
void InvalidateSkbsDisplay()
{
    g_pActiveSkb = 0;
    for (int i = 0; i < g_arrSkbs.size(); i++)
        g_arrSkbs[i]->InvalidateDisplay();
    SkbForgetDisplay();
    func_003997F0();
    func_0039AD10();
}

/* every keyboard prepared for the menu's display, none showing (SOCOM 1's; CGameMenu::LoadFromDesign
 * calls it) */
void PrepSkbsForDisplay(zdb::CNode *node, zdb::CTextureRelocMgr *mgr, C2DFont *font)
{
    g_pActiveSkb = 0;
    SkbPrepDisplay(node, mgr, font, func_00398FC0);
    for (int i = 0; i < g_arrSkbs.size(); i++)
        g_arrSkbs[i]->PrepForDisplay(mgr, font);
}

/* the keyboards deleted and their vector freed (SOCOM II's: CMenuState::UnInit calls it; the name
 * ours, after ZuiInit) */
void ZuiUnInit()
{
    std::for_each(g_arrSkbs.begin(), g_arrSkbs.end(), DeleteSkb());
    FreeVector(g_arrSkbs);
}

/* the keyboards made from UiParams.rdr's SoftKeyboards block (SOCOM 1's; CMenuState::Init calls it) */
void ZuiInit()
{
    CRdrFileHolder file("UiParams.rdr", "data/common");
    _zrdr *skbs = zrdr_findtag(file, "SoftKeyboards");

    for (int i = 0; i < (int)SkbRdrCount(skbs); i++)
        CreateSoftKeyboard(skbs->Item(i));
}

namespace {

/* a keyboard made from its rdr block and added to the keyboards: its look, its key props, its grid
 * of keys (rows of names or codes) and whether an unchanged string counts (SOCOM 1's
 * CreateSoftKeyboard, SOCOM II's split three ways).
 * OPEN, the target's size, ~100 instructions shifted: one register short. Round 12 put in C2DFont
 * (the fonts' constructor 0x38E550 now called as the target does), an int column counter (Item's
 * unsigned index then recomputes x*8 each pass, as the target, which an unsigned counter
 * strength-reduces), the grid store through an inline taking the keyboard (the target reloads skb
 * once a pass into s0), the key bound to a const reference (the ternary's copy then lives at
 * 184(sp), the target's slot) and a const item (its type byte loaded once for Type(), String() and
 * Integer(), as the target). What is left: the grid store reads the key's byte off a REMATERIALISED
 * &key (`addiu v0,sp,184` each pass) and its code through the copy's hoisted &key.m_code (s6),
 * where this build hoists &key itself into a saved register for both reads and so spills the grid
 * (s8 in the target) to the stack. Tried: the key by value, through an inline returning it, passed
 * straight to the store's inline (by reference and by value), a written operator= (casts or the
 * union views, either order) -- none moves the reads off one base. It stays for the member
 * constructors it emits (0x38E550, 0x38E620, 0x38E730, 0x38E770, 0x38E890, 0x38E8D0 byte-exact),
 * CSkbLook() (0x38E790, byte-exact since round 13 made m_sources CSkbBgPieces, a class over
 * vector<CSkbBgPiece>: its destructor 0x38D130 tests `this` three times) and the key vectors'
 * instances: with the pieces' element real, the tail generates in the target's order, and
 * insert<CSkbKey> 0x38F1F0 and the grid's clear 0x38FEF0 match, with the grid's resize 0x38EDC0 and
 * erase 0x38F640.
 * OPEN, the grid's insert 0x38F7D0 (0x5C0 against 0x5D8): the old block's rows destroyed in the
 * target call the deleter's clear and then, for a row's block, two out-of-line accessors that
 * return `this` (0x38FDB0, 0x38FDC0: the capacity pair's first()/alloc(), as SOCOM 1's ~vector<T *>
 * copies call compressed_pair_imp's second() and first()) -- a destructor chain cut at its leaves,
 * one inline level deeper than these headers (README "Level 6, or 8?"); the in-place copies also
 * swap s0/s1 (the class insert's end register, include/vector's insert comment) */
/* Byte-exact since round 39 (0x324; round 38 had it 1 instruction short, the key a copied object at 184, the
 * ternary's temporary then copied member by member). The grid store reads the key's first union through a built
 * address (`addiu v0,sp,184; lbu v0,0(v0)`) while its second goes through the hoisted sp+186. A reference local
 * or an enum-held address is hoisted into a saved register and spills the grid; a cast or a direct read reads
 * the frame. A MODELLING DEVICE gives the per-iteration address: the late-folding guard (SkbFlag; the weapons'
 * round 40, vis_ripple.cpp): the flag stored outside the loops, read through a reference bound at the read, so
 * the loop phase of pass 0 sees a conditional `pp = &key.m_urow`, leaves it in the loop, and pass 1 folds the
 * test away to a plain per-pass assignment. The original's shape is not known. */
void CreateSoftKeyboard(_zrdr *rdr)
{
    CSoftKeyboard *skb = new CSoftKeyboard;
    SkbFlag f;

    f.m_on = 1;
    g_arrSkbs.push_back(skb);
    skb->ParseLook(rdr);
    skb->ParseKeyProps(rdr);
    _zrdr *grid = zrdr_findtag(rdr, "Grid");
    for (int y = 0; y < (int)SkbRdrCount(grid); y++) {
        _zrdr *row = grid->Item(y);
        for (int x = 0; x < row->Count(); x++) {
            const _zrdr *item = row->Item(x);
            CSkbKey key = item->Type() == 3 ? StrToSkbKey(item->String()) : CSkbKey(0, item->Integer());

            SkbSetGridKey(skb, x, y, key, f);
        }
    }
    skb->m_ignoreUnchangedString = zrdr_findtag(rdr, "IgnoreUnchangedString") != 0;
}

}

/* (the next units' and this one's not yet written, by address: a keyboard's elements shown or
 * hidden) */
extern "C" {
void func_00394420();
void func_00398B50();
void func_00399C10(CSoftKeyboard *skb);
}

/* the game menu (zui.cpp's: only its event runner) */
class CGameMenu {
public:
    bool RunEventAnim(ActionItem::EVENT event, const char *arg);
};
void SkbPlaySound(unsigned char which);

extern "C" {

void func_0038C000(CSoftKeyboard *skb, CGameMenu *menu);
}
bool SkbTextUnchanged();
int SkbTypedTextNotBlank();
int SkbEnterKana(CSoftKeyboard *skb);
void SkbTakeText(CGameMenu *menu);

/* the shared key bitmaps given the keyboard's textures (the display unit's, 0x395140) */
void SkbSetKeyTextures(zdb::CTexHandle *tex6, zdb::CTexHandle *tex7, std::vector<zdb::CTexHandle *> *lists,
                       CSkbLook *look);

/* (this unit's out-of-line copies of SOCOM 1's CIntPair members and the look's start position,
 * after their first caller 0x38B440 -- SOCOM 1's zui_skb.cpp called its CIntPair's members out of
 * line too, while zui_skbview.cpp inlines them: the start position's address (0x38B570), the pair's
 * copy (0x38B550) and its halves (0x38B540, 0x38B530); and the cursor put at a grid position,
 * 0x38B8A0) */
struct SKBINTPAIR {
    int m_1st;
    int m_2nd;
};
extern "C" {
SKBINTPAIR *func_0038B570(CSoftKeyboard *skb);
SKBINTPAIR *func_0038B550(SKBINTPAIR *dst, const SKBINTPAIR *src);
int func_0038B540(const SKBINTPAIR *p);
int func_0038B530(const SKBINTPAIR *p);
void func_0038B8A0(CSoftKeyboard *skb, int x, int y);
}

/* (the units after this one, by address: the keyboard's captions and text shown with its fonts and
 * the text (0x398EA0); zui.cpp's menu fade, 0x36A210) */
extern "C" {
void func_00398EA0(CSoftKeyboard *skb, CSkbFonts *fonts, const char *text);
void func_0036A210(float t);
}
/* the display set going as the keyboard opens (zui_skbview.cpp's, 0x395540) */
void SkbStartDisplay(CSoftKeyboard *skb, C2DFont *font);

/* the keyboard shown with a text, unless one is showing: its cursor at its start position, its
 * node lists laid out, its text, captions and caps made, its node on, the active one, its first
 * element set shown, the menu faded to half, its IgnoreUnchangedString taken (SOCOM 1's ShowSkb,
 * SOCOM II's with the text; 0x38B440, the first caller of the CIntPair copies before it; SkbOpen
 * calls it out of line: pinned) */
#pragma auto_inline off
void CSoftKeyboard::ShowSkb(const char *text)
{
    if (!g_pActiveSkb) {
        SKBINTPAIR pos;

        func_0038B550(&pos, func_0038B570(this));
        int x = func_0038B540(&pos) - 1;
        func_0038B8A0(this, x, func_0038B530(&pos) - 1);
        SkbSetKeyTextures(m_17c, m_180, m_texLists.m_lists, this);
        func_00398EA0(this, &m_fonts, text);
        SkbStartDisplay(this, &m_fonts.m_fonts[1]);
        m_node->SetActive(true);
        g_pActiveSkb = this;
        ShowElements(0);
        func_0036A210(0.5f);
        g_bIgnoreUnchanged = m_ignoreUnchangedString;
    }
}
#pragma auto_inline reset

/* a keyboard by its name, or none (ours) */
static inline CSoftKeyboard *FindSkb(const char *name)
{
    for (int i = 0; i < g_arrSkbs.size(); i++)
        if (!strcasecmp(g_arrSkbs[i]->m_name.c_str(), name))
            return g_arrSkbs[i];
    return 0;
}

/* the keyboard named by the look's i'th string switched to, its cursor at its start position
 * (0x38BE80; the name ours: the key handler 0x38D200 calls it with a key's code). The null name's
 * arm first: the target lays `to = 0` ahead of the search */
void CSoftKeyboard::SwitchToNamed(int i)
{
    const char *name = i < m_strings.size() ? m_strings[i].c_str() : 0;
    CSoftKeyboard *to;

    if (!name)
        to = 0;
    else
        to = FindSkb(name);

    if (to) {
        SKBINTPAIR pos;

        SwitchTo(to);
        func_0038B550(&pos, func_0038B570(to));
        int x = func_0038B540(&pos) - 1;
        func_0038B8A0(to, x, func_0038B530(&pos) - 1);
    }
}

/* a valve (zanim.h's CValve; the stand-in util_memcard.cpp and util_loc.cpp carry: the unit
 * reaches only its value and callbacks) */
enum VALVE_TYPE {};
enum VALVE_STATE {
    VALVE_SAME,
    VALVE_ON,
    VALVE_OFF
};
class CValve {
public:
    static CValve *Create(const char *name, VALVE_TYPE type);
    static CValve *Create(const char *name, unsigned int value, VALVE_TYPE type);
    static CValve *GetByName(const char *name);
    void MakeCallbacks(VALVE_STATE state);

    char *m_name;   // 0x0
    unsigned int m_value : 16;   // 0x4
};

/* CValve::SetValue, inlined (util_memcard.cpp's SetValveValue, taking a bool here: the target
 * re-extends the value at each use) */
static inline void SetValveValue(CValve *valve, bool value)
{
    VALVE_STATE state = VALVE_SAME;

    if (valve->m_value != value)
        state = value == 0 ? VALVE_OFF : VALVE_ON;
    valve->m_value = value;
    if (state != VALVE_SAME)
        valve->MakeCallbacks(state);
}

/* the chat recipient's valve, by name (ours: a pointer in data, 0x3FABB8 -- 0x38BFE0 sets the
 * valve, ShowElements reads it) */
static const char *s_chatRecipientValve = "ChatRecipient";

/* the recipient key toggled: the ChatRecipient valve made with its new state (0x38BFE0; the name
 * ours -- SkbTogglePair's callback from the key handler 0x38D200 and the USB keys' tab) */
void SkbSetChatRecipient(bool on)
{
    CValve::Create(s_chatRecipientValve, on, (VALVE_TYPE)1);
}

/* the display unit's: whether key 11 shows its wide cap (0x397840: a byte it keeps at 0x3E04C0;
 * passed to KeyCap's unsigned char, it is narrowed at the call) */
extern "C" unsigned char func_00397840();

/* a bitmap's node shown or hidden, if it has one (zui_skb.h's CBmpWithNode) */
inline void CBmpWithNode::SetShown(bool on)
{
    if (m_node)
        m_node->SetActive(on);
}

/* the keyboard's elements shown or hidden: the recipient key's state bitmap -- state 1 while the
 * ChatRecipient valve is on -- and key 11's wide or narrow cap by the display's flag; hidden, the
 * two the tick shows for a USB keyboard as well; then every key's node (0x38B580; the name ours) */
void CSoftKeyboard::ShowElements(bool on)
{
    if (m_1c0.HasNode()) {
        if (on) {
            CValve *valve = CValve::GetByName(s_chatRecipientValve);
            int chat = valve ? valve->m_value : 0;

            if (RecipState(chat).m_node)
                RecipState(chat).m_node->SetActive(true);
        } else {
            m_1c0.SetShown(false);
            m_270.SetShown(false);
        }
    }
    if (on)
        KeyCap(func_00397840()).SetShown(true);
    else {
        m_320.SetShown(false);
        m_3d0.SetShown(false);
    }
    if (!on) {
        if (m_480.HasNode())
            m_480.SetShown(false);
        if (m_530.HasNode())
            m_530.SetShown(false);
    }
    for (CSkbKeyMap::iterator it = m_keyProps.begin(); it != m_keyProps.end(); ++it)
        (*it).second->SetShown(on);
}

/* the display unit's root node (SkbSetPurpose, which names the keyboard to open, is zui_skb.h's) */
extern zdb::CNode *g_skbDisplayNode;

/* the pads (zinput.h's CInput, which this unit cannot include beside zui_spec.h: its pads only) and
 * whether a USB keyboard is plugged in (the world lane's KeyboardAttached) */
#ifndef ZINPUT_H
class CInput {
public:
    static CPad *m_pads[2];
};
#endif
bool KeyboardAttached();

/* the display unit's: the display ticked by the frame's time, its count of key repeats (0x3949C0,
 * SkbTickDisplay: the UI lane's round 32 wrote and named it) */
int SkbTickDisplay(CSoftKeyboard *skb, float dT);
extern "C" {
/* the display unit's: the next event's key (0x3978C0); whether the display is busy (0x396EC0); the
 * scaled-in hook (0x398BB0). This unit's key handler (0x38DFE0) */
/* Z_PORT: func_003978C0 returns its draft's s8 -- on the host in AL alone, so read as int it carried the callee's stale upper bytes
 * (tools/draftret.py -all, lane drafts; the EE returns the whole register: the PS2 build keeps the int) */
#if Z_PORT
signed char func_003978C0();
#else
int func_003978C0();
#endif
void func_00398BB0();

}
/* whether the display is busy scaling (the display unit's SkbScaling, 0x396EC0) */
bool SkbScaling();
/* the keyboard's scaling stepped, 1 scaled up, 2 scaled down (the display unit's SkbScale) */
unsigned char SkbScale(CSoftKeyboard *skb, float dT);

extern "C" {
/* the cursor moved in a direction (0x38DFC0: through 0x38CB80, SkbMoveCursor's jump) */
void func_0038DFC0(unsigned char dir, CPad *pad);
}
/* the cursor's key pressed (0x38D200) */
void SkbPressKey(const CSkbKey &key, CSoftKeyboard *skb, CPad *pad, CGameMenu *menu);
/* the two edit keys: the cursor back and on a character (the keys unit's) */
void SkbCursorBack(CSoftKeyboard *skb);
void SkbCursorForward(CSoftKeyboard *skb);

/* the keys unit's: the text's clearing, switching and closing, a jamo typed, a character typed
 * (SkbTypeCased, 0x399E90), the recipient toggle's callback (SkbSetChatRecipient, above) and the
 * lock key's */
bool SkbClearText(CSoftKeyboard *skb);
void SkbTypeOrBack(CSoftKeyboard *skb);
void SkbShowKeyRows(CPad *pad, CSoftKeyboard *skb, bool row2);
void SkbHangulClear();
void SkbSwitchText(CSoftKeyboard *skb);
void SkbCloseText0(CSoftKeyboard *skb);
/* zui_hangul.cpp's JAMO, a byte enum (33 letters, the rest of its enumerators there) */
enum JAMO { JAMO_COUNT = 33 };
void SkbTypeJamo(int arg, JAMO jamo, CPad *pad);
void SkbToggleBmp4();
void SkbTogglePair(CBmpWithNode *a, CBmpWithNode *b, void (*onToggle)(bool));
void SkbTypeCased(unsigned short c, bool shifted, bool wide, CSoftKeyboard *skb);
void SkbSetChatRecipient(bool on);

/* a capital letter: A-Z, or Latin-1's capitals but the multiplication sign (ours) */
static inline bool SkbIsAsciiUpper(unsigned short c)
{
    bool r = false;

    if (c >= 'A' && c <= 'Z')
        r = true;
    return r;
}
/* (the bool off region: the target's test is an int all through, no narrowing anywhere -- `sltu v0,zero,a0`
 * on the first test's byte, `slti; xori` for the `>=` -- so the int results of comparisons a chain of
 * ifs passes along in one register. Round 38; round 32 had reached the first operand with `||`, whose
 * nested `&&` normalises each stage with another sltu) */
#pragma bool off
static inline int SkbIsLatinUpper(unsigned short c)
{
    int r = c >= 0xC0;

    if (r)
        r = c < 0xDF;
    if (r)
        r = c != 0xD7;
    return r;
}
static inline int SkbIsUpper(unsigned short c)
{
    int r = !!SkbIsAsciiUpper(c);

    if (!r)
        r = SkbIsLatinUpper(c);
    return r;
}
#pragma bool on

/* a key of the keyboard pressed (0x38D200; the name ours): a character key types its letter in
 * lower case, a function key (row 1) does its job -- 7 the shift lock --, a jamo key types its jamo
 * and a switch key switches keyboards; then the shift lock set by whether it was the lock key, the
 * key rows shown again and the sound played for it. Written round 29, byte-exact and named since round
 * 38 (SkbHandleKey calls it): the capital test (SkbIsUpper's note), the lock a value-form `&&` (each
 * stage's `andi s0,v0,0xff` in the target), the jamo argument the JAMO byte enum (`lbu a1,2(s4)`, where
 * a signed char parameter narrows the load to lb: the chain SkbTypeJamo / SkbHangulTypeJamo /
 * SkbHangulType / KeyToJamo all take or give the enum, their code alike). The letter caser 0x39A8D0 opens
 * with the same test (on c - 32, its flag unnarrowed) */
void SkbPressKey(const CSkbKey &key, CSoftKeyboard *skb, CPad *pad, CGameMenu *menu)
{
    switch (key.m_urow) {
    case 0: {
        unsigned short c = key.m_code;

        if (SkbIsUpper(c))
            c += 32;
        else if (c == 0x160)
            c = 0x161;
        else if (c == 0x178)
            c = 0xFF;
        bool wide = false;

        if (skb->m_320.m_node && skb->m_320.m_node->m_active)
            wide = true;
        SkbTypeCased(c, SkbShifted2(pad), wide, skb);
        SkbHangulClear();
        break;
    }
    case 1:
        switch (key.m_code) {
        case 2:
            SkbTypeOrBack(skb);
            break;
        case 3:
            SkbClearText(skb);
            break;
        case 0:
            SkbToggleLock2();
            SkbShowKeyRows(pad, skb, skb->m_174);
            SkbPlaySound(3);
            break;
        case 1:
            SkbTogglePair(&skb->m_1c0, &skb->m_270, SkbSetChatRecipient);
            break;
        case 6:
            SkbTakeText(menu);
            SkbPlaySound(3);
            break;
        case 4:
            skb->OnEnterKey(menu);
            break;
        case 5:
            func_0038C000(skb, menu);
            break;
        case 8:
            SkbToggleBmp4();
            break;
        case 12:
            SkbSwitchText(skb);
            break;
        case 13:
            SkbCloseText0(skb);
            break;
        }
        break;
    case 2:
        SkbTypeJamo((int)skb, (JAMO)key.m_code, pad);
        break;
    case 3:
        skb->SwitchToNamed(key.m_code - 1);
        SkbPlaySound(3);
        break;
    }
    bool lock = key.m_urow == 1 && key.m_code == 7;

    SkbToggleShiftLock(lock);
    SkbShowKeyRows(pad, skb, skb->m_174);
    if (lock)
        SkbPlaySound(3);
}

/* a key event of the showing keyboard: the four cursor moves (events 1-4 move up, down, left and
 * right: 3, 1, 2, 4 -- ours), the cursor's key (5), the two edit keys (6, 7) (0x38DFE0; the name
 * ours) */
void SkbHandleKey(int key, CPad *pad, CGameMenu *menu)
{
    switch ((unsigned char)key) {
    case 1:
        func_0038DFC0(3, pad);
        break;
    case 2:
        func_0038DFC0(1, pad);
        break;
    case 3:
        func_0038DFC0(2, pad);
        break;
    case 4:
        func_0038DFC0(4, pad);
        break;
    case 5:
        SkbPressKey(g_pActiveSkb->GetCurKey(), g_pActiveSkb, pad, menu);
        break;
    case 6:
        SkbCursorBack(g_pActiveSkb);
        break;
    case 7:
        SkbCursorForward(g_pActiveSkb);
        break;
    }
}

/* the pad's key event this frame (0x394F60, zui_skbview.cpp's: a byte enum, 1-4 the cursor moves, 5
 * the cursor's key, 6 and 7 the edit keys). Its caller takes the whole return register on (the
 * target tests its low byte and hands v0 itself to SkbHandleKey), so the PS2 build declares it int;
 * on the host the byte comes back in AL alone, so the port declares the enum */
#if Z_PORT
enum SKBKEY { SKBKEY_NONE, SKBKEY_1, SKBKEY_2, SKBKEY_3, SKBKEY_4, SKBKEY_5, SKBKEY_6, SKBKEY_7 };
SKBKEY SkbPadKeyEvent(CPad *pad);
#else
int SkbPadKeyEvent(CPad *pad);
#endif

/* the showing keyboard's turn at the pad (0x38DC00; CGameMenu::HandlePad calls it, the name
 * ours): none showing, the pad not taken; while it scales, taken and nothing done; else a key event
 * handled, or with none the pad handed to the keyboard. Written for the port (lane net): its draft
 * read the showing keyboard at its image address (0x49ECD0), which on the host is not
 * g_pActiveSkb -- the LAN player name's keyboard never saw the pad */
extern "C" int func_0038DC00(CPad *pad, CGameMenu *menu)
{
    if (!g_pActiveSkb)
        return 0;
    if (SkbScaling())
        return 1;
    int key = SkbPadKeyEvent(pad);

    if ((unsigned char)key)
        SkbHandleKey(key, pad, menu);
    else
        g_pActiveSkb->HandlePad(pad, menu);
    return 1;
}

/* the showing keyboard ticked: the display's key events handled (when the menu takes input), the
 * USB toggles' bitmaps shown while a keyboard is plugged in, its scaling stepped -- grown, its first
 * element set shown; shrunk away, its node and the display's hidden, none showing (0x38D8F0; the
 * name ours: CGameMenu's tick 0x3654C0 calls it) */
void SkbTick(CGameMenu *menu, bool input, float dT)
{
    if (g_pActiveSkb) {
        int n = SkbTickDisplay(g_pActiveSkb, dT);

        if (input) {
            for (int i = 0; i < n; i++)
                SkbHandleKey(func_003978C0(), CInput::m_pads[0], menu);
        }
        CSoftKeyboard *skb = g_pActiveSkb;

        if (!SkbScaling() && skb->m_480.m_node) {
            bool on = KeyboardAttached();

            if (skb->m_480.m_node)
                skb->m_480.m_node->SetActive(on);
            if (skb->m_530.m_node)
                skb->m_530.m_node->SetActive(on);
        }
        /* an if chain: a switch tests 2 first */
        unsigned char scaled = SkbScale(skb, dT);

        if (scaled == 1) {
            skb->ShowElements(1);
            func_00398BB0();
        } else if (scaled == 2) {
            skb->m_node->SetActive(false);
            g_skbDisplayNode->SetActive(false);
            g_pActiveSkb = 0;
        }
    }
}

namespace {

/* the text the keyboard opens with (0x49EC70, the unit's first static: only SkbOpen reads it, an
 * empty string; the name ours) */
char s_openText[0x40];

}

/* the UI command opening the keyboard its record names (KEYBOARD's when it names none) once the
 * display unit has set up from it, with the empty text, the display's root on, skb_done set to
 * whether none was found, the sound played (0x38D770; the name ours: the command table's handler
 * 0x2808D0 jumps here with the command and the time step, as SOCOM 1's OnSetSkbPurpose jumps to
 * UiSetSkbPurpose -- the command passed on to SkbSetPurpose in a0 untouched). The valve's value
 * a ternary: the target computes it at each of the setter's uses, after the value's load (`!skb`
 * is computed once, ahead of it) */
bool SkbOpen(C2DAnimCmdHdr *hdr, float *dT)
{
    const char *p = SkbSetPurpose((UISkbOpenCmd *)hdr);
    const char *name;

    if (*p)
        name = p;
    else
        name = "KEYBOARD";
    CSoftKeyboard *skb;

    if (!name)
        skb = 0;
    else
        skb = FindSkb(name);
    if (skb) {
        skb->ShowSkb(s_openText);
        g_skbDisplayNode->SetActive(true);
    }
    SetValveValue(CValve::Create("skb_done", (VALVE_TYPE)1), skb ? false : true);
    SkbPlaySound(0);
    return true;
}

extern "C" {
/* the cursor's two steps (0x38C4B0, 0x38C4C0: SOCOM 1's Local Decr and Incr) */
int func_0038C4B0(int i);
int func_0038C4C0(int i);
}

/* the cursor's bitmap put on a key (the display unit's) */
void SkbPlaceCursor(CSkbKeyProps *props);

/* the cursor moved along an axis by a step until it lands on another key that is set: the old key
 * let go, the cursor put on the new one, the move's sound (0x38C130; the name ours: SOCOM 1's
 * SyncHighlightToGridPos and CSkbGrid::MoveToNextPos, the latter inlined here) */
void SkbMoveAlong(CSoftKeyboard *skb, SKBAXIS axis, int (*step)(int))
{
    void (C2DButton::*normal)() = &C2DButton::SetNormal;

    skb->SetCurKeyState(normal);
    const CSkbKey &start = skb->GetCurKey();
    const CSkbKey *key;

    do {
        skb->m_grid.MoveToNextPos(&g_iSkbGridPosX, &g_iSkbGridPosY, axis, step);
        key = &skb->GetCurKey();
    } while (!(*key != start) || !key->IsSet());
    SkbPlaceCursor(skb->GetCurKeyProps());
    SkbPlaySound(2);
}

/* the keyboard's display forgotten: no node and no grid size, its texture lists freed, its six
 * bitmaps' nodes cleared, its fonts unloaded and every key's display forgotten (SOCOM 1's,
 * rewritten for SOCOM II's members; the constructor calls it) */
void CSoftKeyboard::InvalidateDisplay()
{
    m_node = 0;
    m_17c = 0;
    m_180 = 0;
    m_texLists.Free();
    m_1c0.Slot10(0);
    m_270.Slot10(0);
    m_480.Slot10(0);
    m_530.Slot10(0);
    m_320.Slot10(0);
    m_3d0.Slot10(0);
    m_fonts.Unload();
    for (CSkbKeyMap::iterator it = m_keyProps.begin(); it != m_keyProps.end(); ++it)
        (*it).second->InvalidateDisplay();
}

/* up or down (directions 1 and 2) move within the column (ours) */
static inline bool SkbIsVertical(unsigned char dir)
{
    return dir == 1 || dir == 2;
}

/* the cursor moved one key in a direction: 1 up, 2 down, 3 left, 4 right (0x38C450; 0x38CB80 jumps
 * here; the name ours) */
void SkbMoveCursor(CSoftKeyboard *skb, unsigned char dir)
{
    /* the axis into a local first: in the call's list it would be chosen after the step */
    SKBAXIS axis = SkbIsVertical(dir) ? SKB_AXIS_ROW : SKB_AXIS_COLUMN;

    SkbMoveAlong(skb, axis, dir == 2 || dir == 4 ? func_0038C4C0 : func_0038C4B0);
}

/* the cursor moved, by the keyboard's pad handler for a direction (0x38CB80: 0x38DFC0 jumps to it
 * with the active keyboard; it jumps on to SkbMoveCursor). Written for the port, M3: its draft
 * called SkbMoveCursor with neither the keyboard nor the direction (the EE's a0 and a1 passed on) */
extern "C" void func_0038CB80(CSoftKeyboard *skb, unsigned char dir)
{
    SkbMoveCursor(skb, dir);
}

/* a count of none (ours: an inline bool returning the negation, materialised before each branch) */
static inline bool IsNone(int n)
{
    return !n;
}

/* the key rows shown for the piece list in use (the display unit's, 0x394520) */
void SkbShowKeyRows(CPad *pad, CSoftKeyboard *skb, bool row2);
/* the text cursor's or the composition's back step (zui_skbkeys.cpp's, 0x399C20) */
void SkbTypeOrBack(CSoftKeyboard *skb);
/* a key read this frame (zin_keyboard.cpp's KeyInput, 32 bytes) and its reader */
struct KeyInput {
    unsigned char code;
    int shift;
    int ctrl;
    int alt;
    int _10;
    int caps;
    int _18[2];
};
int GetKeyReadThisFrame(KeyInput *key);
/* the USB keyboard's key handled (0x38C630, below) */
void SkbUsbKey(CSoftKeyboard *skb, CGameMenu *menu, KeyInput *key);
/* the other edit string selected (zui_skbkeys.cpp's, 0x399100) */
void SkbToggleTextSel(CSoftKeyboard *skb);

/* the pad's buttons handled, while the keyboard is not scaling: cross pressed and let go presses
 * and lights the cursor's key, circle enters, triangle closes (the menu's event 29 run first), R1
 * toggles the second lock, square types or steps back, select toggles; L1 pressed or let go shows
 * the shifted keys; then the USB keyboard's keys read this frame (0x38C990; ours: SOCOM 1's
 * HandleInput did it all in one) */
void CSoftKeyboard::HandlePad(CPad *pad, CGameMenu *menu)
{
    if (SkbScaling())
        return;
    if (pad->m_state[PAD_CROSS] == KEY_FALLING) {
        void (C2DButton::*pressed)() = &C2DButton::Slot27;

        SetCurKeyState(pressed);
    } else if (pad->m_state[PAD_CROSS] == KEY_RISING) {
        void (C2DButton::*active)() = &C2DButton::SetActive;

        SetCurKeyState(active);
    } else if (pad->m_state[PAD_CIRCLE] == KEY_FALLING)
        OnEnterKey(menu);
    else if (pad->m_state[PAD_TRIANGLE] == KEY_FALLING) {
        menu->RunEventAnim((ActionItem::EVENT)29, 0);
        ShutdownBegin(menu);
    } else if (pad->m_state[PAD_TRIGGER_R1] == KEY_FALLING) {
        SkbToggleLock2();
        SkbShowKeyRows(pad, this, m_174);
    } else if (pad->m_state[PAD_SQUARE] == KEY_FALLING)
        SkbTypeOrBack(this);
    else if (pad->m_state[PAD_SELECT] == KEY_FALLING)
        SkbToggleTextSel(this);
    if (pad->m_state[PAD_TRIGGER_L1] == KEY_FALLING || pad->m_state[PAD_TRIGGER_L1] == KEY_RISING)
        SkbShowKeyRows(pad, this, m_174);
    KeyInput key;

    while (GetKeyReadThisFrame(&key))
        SkbUsbKey(this, menu, &key);
}

/* the keys unit's USB key handlers (each given the key and the keyboard as its word), the space
 * typed (0x39AD00), a character typed (0x399040) and the kana entry ended (0x399C00); the escape
 * key's close (0x38BE40: ShutdownBegin, then the menu's event 29) */
struct SKBUSBKEY;
void SkbUsbLetter(const SKBUSBKEY *key, int arg, bool korean);
void SkbUsbDigit(const SKBUSBKEY *key, int arg);
void SkbUsbPunct(const SKBUSBKEY *key, int arg);
void SkbUsbDash(const SKBUSBKEY *key, int arg);
extern "C" {
void func_0039AD00(CSoftKeyboard *skb);
void func_00399040(int c, int arg);
void func_00399C00();
void func_0038BE40(CSoftKeyboard *skb, CGameMenu *menu);
}
/* the keypad's characters by HID usage from 89 (keypad 1-9, 0 and the point; zui_skb.cpp's), a
 * halfword in a word as the keys unit's tables hold them (SKBCHAR: the name ours) */
struct SKBCHAR {
    unsigned short c;
    unsigned short _2;
};
extern SKBCHAR s_padChars[11];

/* a USB keyboard's key (0x38C630; the name ours): letters, digits and punctuation through the keys
 * unit's handlers, the keypad's digits while num lock is on, the edit keys, the bracket keys
 * shifted or not; the kana entry ended after any key but a letter, backspace and the grave key.
 * HandlePad calls it for each key read this frame (written round 30: byte-exact on the first build,
 * the switch's cases in reverse of their compare chain, keypad / taking the chain's 47 in a0) */
void SkbUsbKey(CSoftKeyboard *skb, CGameMenu *menu, KeyInput *key)
{
    bool shift = key->shift != 0;
    int code = key->code;
    bool endKana = true;

    if (code >= 4 && code < 30) {
        SkbUsbLetter((const SKBUSBKEY *)key, (int)skb, skb->m_174);
        endKana = false;
    } else if (code >= 30 && code < 40)
        SkbUsbDigit((const SKBUSBKEY *)key, (int)skb);
    else if (code >= 49 && code < 57 && code != 53)
        SkbUsbPunct((const SKBUSBKEY *)key, (int)skb);
    else if (code >= 89 && code < 100) {
        if (key->_18[0])
            func_00399040(s_padChars[code - 89].c, (int)skb);
    } else {
        switch (code) {
        case 40:
            skb->OnEnterKey(menu);
            break;
        case 41:
            func_0038BE40(skb, menu);
            break;
        case 42:
            SkbTypeOrBack(skb);
            endKana = false;
            break;
        case 43:
            SkbTogglePair(&skb->m_1c0, &skb->m_270, SkbSetChatRecipient);
            break;
        case 44:
            func_0039AD00(skb);
            break;
        case 45:
            SkbUsbDash((const SKBUSBKEY *)key, (int)skb);
            break;
        case 79:
            SkbCursorForward(skb);
            break;
        case 80:
            SkbCursorBack(skb);
            break;
        case 84:
            func_00399040('/', (int)skb);
            break;
        case 85:
            func_00399040('*', (int)skb);
            break;
        case 86:
            func_00399040('-', (int)skb);
            break;
        case 87:
            func_00399040('+', (int)skb);
            break;
        case 88:
            skb->OnEnterKey(menu);
            break;
        case 46:
            func_00399040((char)(shift ? '+' : '='), (int)skb);
            break;
        case 47:
            func_00399040((char)(shift ? '{' : '['), (int)skb);
            break;
        case 48:
            func_00399040((char)(shift ? '}' : ']'), (int)skb);
            break;
        case 53:
            func_00399040((char)(shift ? '~' : '`'), (int)skb);
            endKana = false;
            break;
        }
    }
    if (endKana)
        func_00399C00();
}

/* the enter key: nothing while 0x3999D0 says so; an unchanged string (when that counts) or an
 * empty one goes to 0x38C000, anything else is taken and the keyboard closes (SOCOM II's; the
 * name ours) */
void CSoftKeyboard::OnEnterKey(CGameMenu *menu)
{
    if (!SkbEnterKana(this)) {
        bool unchanged = false;

        if (g_bIgnoreUnchanged && SkbTextUnchanged())
            unchanged = true;
        bool empty = false;

        if (IsNone(SkbEmptyAllowed()) && IsNone(SkbTypedTextNotBlank()))
            empty = true;
        if (unchanged || empty) {
            func_0038C000(this, menu);
            return;
        }
        SkbTakeText(menu);
        ShutdownBegin(menu);
        SkbPlaySound(4);
    }
}

/* the keyboard closed with the menu's event 29 (ON_SKB_CANCEL) run after it (0x38C000: the enter
 * key's unchanged or empty text, and SkbPressKey's; the cancel sound after it) and the escape key's
 * close (0x38BE40, SkbUsbKey's: no sound). The names unknown. Written for the port, M3: the drafts
 * called ShutdownBegin with neither the keyboard nor the menu (the EE's a0 and a1 passed on) */
extern "C" void func_0038C000(CSoftKeyboard *skb, CGameMenu *menu)
{
    skb->ShutdownBegin(menu);
    menu->RunEventAnim((ActionItem::EVENT)29, 0);
    SkbPlaySound(3);
}

extern "C" void func_0038BE40(CSoftKeyboard *skb, CGameMenu *menu)
{
    skb->ShutdownBegin(menu);
    menu->RunEventAnim((ActionItem::EVENT)29, 0);
}

/* the keyboard closing: the cursor's key let go, its elements hidden, the shared pieces put away,
 * the menu's event 16 run (SOCOM 1's ShutdownBegin, SOCOM II's helpers out of line) */
void CSoftKeyboard::ShutdownBegin(CGameMenu *menu)
{
    void (C2DButton::*normal)() = &C2DButton::SetNormal;

    SetCurKeyState(normal);
    ShowElements(0);
    func_00394420();
    func_00398B50();
    func_00399C10(this);
    menu->RunEventAnim(ActionItem::ON_SKB_CLOSE, 0);
    SkbPlaySound(1);
}

/* the cursor's key let go, this keyboard's node hidden and the other's shown, the other made the
 * active one and its two element sets shown (SOCOM II's; the name ours) */
void CSoftKeyboard::SwitchTo(CSoftKeyboard *to)
{
    SkbSetKeyTextures(to->m_17c, to->m_180, to->m_texLists.m_lists, to);
    void (C2DButton::*normal)() = &C2DButton::SetNormal;

    SetCurKeyState(normal);
    m_node->SetActive(false);
    to->m_node->SetActive(true);
    g_pActiveSkb = to;
    to->ShowElements(0);
    to->ShowElements(1);
}

/* the key's button put into a state, if it has one (SOCOM 1's, instruction for instruction; called
 * out of line everywhere: pinned) */
#pragma auto_inline off
void CSkbKeyProps::SetButtonState(void (C2DButton::*state)())
{
    if (m_button)
        (m_button->*state)();
}
#pragma auto_inline reset

/* the props of the key under the cursor, or none (SOCOM II's: FindKeyProps of GetCurKey, both
 * inlined; the name ours). Round 14: the row test is materialised (slt, xori, the size's sltu, andi)
 * as the target's because IsValidPos tests IsValidRow `!= false` (zui_skb.h), and FindKeyProps'
 * end() is taken into a local (as an argument of the iterator's `!=` it was a level too deep here,
 * calling the tree's tail() out of line) */
inline CSkbKeyProps *CSoftKeyboard::GetCurKeyProps()
{
    return FindKeyProps(GetCurKey());
}

inline void CSoftKeyboard::SetCurKeyState(void (C2DButton::*state)())
{
    if (GetCurKeyProps())
        GetCurKeyProps()->SetButtonState(state);
}

/* the keys named in a keyboard's rdr beside the letters (0x3FACC0, 0x3FACE0 and 0x3FAC60; the names
 * ours): the five characters' names and the characters, and the fourteen action keys */
static const char *s_charKeyNames[5] = {"Quote1", "Quote2", "ParenL", "ParenR", "Space"};
static const char *s_charKeyChars = "'\"() ";
static const char *s_actionKeyNames[14] = {"CapsLock", "Recip", "BackSpace", "Clear", "Enter", "Exit", "Apply",
                                           "Shift", "Legend", "Dakuten", "Handakuten", "WideNarrow",
                                           "MsgPlayer", "Action2"};

extern "C" int strncasecmp(const char *a, const char *b, size_t n);
/* zui_hangul.cpp's jamo by name (JAMO_COUNT for none) */
JAMO FindJamo(const char *name);


namespace {

/* the key a name in the rdr gives (0x38DA70, SOCOM 1's StrToSkbKey; ParseKeyProps and
 * CreateSoftKeyboard call it): none for no name, a single character as itself, "Switch<n>" the
 * switch key n (row 3, SOCOM II's), a named character, an action key (row 1, by its index) or a
 * jamo (row 2, SOCOM II's), else none. The switch key is built in a frame slot and copied out (a
 * local returned through a reference: returned by name, MW scalarises it), the jamo's in the
 * result itself (a constructor: a named local is scalarised and stored at the end) */
CSkbKey StrToSkbKey(const char *name)
{
    if (!name)
        return CSkbKey();
    if (strlen(name) == 1)
        return CSkbKey(0, (unsigned char)name[0]);
    if (!strncasecmp(name, "Switch", 6)) {
        CSkbKey k;
        CSkbKey &r = k;

        k.Set(3, atoi(name + 6));
        return r;
    }
    for (unsigned int i = 0; i < 5; i++) {
        if (!strcasecmp(name, s_charKeyNames[i]))
            return CSkbKey(0, (unsigned char)s_charKeyChars[i]);
    }
    for (unsigned int i = 0; i < 14; i++) {
        if (!strcasecmp(name, s_actionKeyNames[i]))
            return CSkbKey(1, (unsigned char)i);
    }
    return CSkbKey((unsigned char)FindJamo(name));
}

}

/* a key and its props paired for the map, the key taken by value (ours: as SOCOM 1's make_pair,
 * whose key parameter is a copy -- the target block-copies it, then copies it into the pair and
 * that into the map's value) */
static inline std::pair<CSkbKey, CSkbKeyProps *> SkbKeyPair(CSkbKey key, CSkbKeyProps *props)
{
    return std::pair<CSkbKey, CSkbKeyProps *>(key, props);
}

/* an int the rdr may give, else the default (ours: as the display unit's) */
static inline int SkbFindInt(_zrdr *rdr, const char *tag, int def)
{
    int i = def;

    zrdr_findint(rdr, tag, &i, 1);
    return i;
}

/* a rectangle from a place and a size, inlined in place here where the display unit calls its copy
 * out of line (0x396C80, zui_skbview.cpp pins it): the header's declaration is defined `inline` for this
 * unit -- the ctor is an inline of the original's header, the look parser's calls the cut ones */
inline CSkbRect::CSkbRect(const CIntPair &pos, const CIntPair &size)
{
    m_pos[0] = pos.Get1st();
    m_pos[1] = pos.Get2nd();
    m_size[0] = size.Get1st();
    m_size[1] = size.Get2nd();
}

/* the spec given to the props found (ours, A MODELLING SHAPE: an inline whose argument holds the find
 * defers that to the next inline pass -- the arm's int and the find's iterator take their frame slots
 * in the order the expansions make them, 208 then 204, where a top-level FindKeyProps is expanded in
 * pass 0 and the ternary's arm, a level down under the copy constructor, in pass 1. SkbFindProps is
 * FindKeyProps with the end passed in: FindKeyProps itself, a pass later, is cut at its tail() call at
 * level 5, and `#pragma inline_depth(6)` costs SkbMoveAlong 0x38C130, which keeps the level-5 cut) */
static inline void SkbSetSpec(CSkbKeyProps *props, _zrdr *spec)
{
    props->SetSpec(spec);
}

static inline CSkbKeyProps *SkbFindProps(CSkbKeyMap &map, const CSkbKey &key, CSkbKeyMap::iterator e)
{
    CSkbKeyMap::iterator i = map.find(key);

    if (i != e)
        return (*i).second;
    return 0;
}

/* the keys' props a keyboard's KeyProps list gives: each item's Key (a name, or a code), its Pos and
 * Size and its ButtonSpec (0x38DCB0; CreateSoftKeyboard calls it; the name ours). Byte-exact since
 * round 38: the rectangle built in place by its own constructor (no zeroing, no copy), the ButtonSpec
 * tag read into a local first, SkbSetSpec's deferral */
void CSoftKeyboard::ParseKeyProps(_zrdr *rdr)
{
    _zrdr *list = zrdr_findtag(rdr, "KeyProps");

    for (int i = 0; i < (int)SkbRdrCount(list); i++) {
        _zrdr *item = list->Item(i);
        const char *name = zrdr_findstring(item, "Key");
        CSkbKey key = name ? StrToSkbKey(name) : CSkbKey(0, SkbFindInt(item, "Key", 0));

        AddKeyProps(key, CSkbRect(ReadIntPair(item, "Pos"), ReadIntPair(item, "Size")));
        _zrdr *spec = zrdr_findtag(item, "ButtonSpec");

        SkbSetSpec(SkbFindProps(m_keyProps, key, m_keyProps.end()), spec);
    }
}

/* a key's props found, or made and mapped -- a key of row 2 sets 0x174 -- then given the key's
 * place and size (0x38B770; ParseKeyProps calls it; the name ours). Written round 15 for the map's
 * insert_one 0x38EC10 and insert_node_at 0x38EF50, byte-exact through it.
 * OPEN, 0xFC against 0x124: the target keeps the insert's three temporaries in memory -- the key
 * block-copied (lh/sh, lh/sh) to 104, a pair<CSkbKey, CSkbKeyProps *> at 80 copy-constructed from
 * it (lb/lhu) with the props stored and reloaded, the map's value at 88 copied from that -- where
 * MW scalarises every form tried: this by-value helper (SOCOM 1's make_pair takes its key by value:
 * its pair constructor 0x3A8E40 is out of line there), include/utility's make_pair, a named pair,
 * value_type(pair), a local key copy. Fields kept in memory point at MSL's pair holding them in a
 * base class (the deque iterator's tell, round 14 of the MSL headers) -- tried in the MSL headers'
 * round 16 (include/utility's comment): the base folds as well once the pair inlines; what does give
 * the key copy and the value word for word (0x10C) is std::make_pair by value with CSkbKey's copy
 * left implicit (a by-value argument is then copied bitwise, as the target's lh/sh), its m_row/m_code
 * views first in their unions and its assignment written over m_urow/m_scode (this unit stays at 98)
 * -- the pair temporary between them is still folded.
 * Round 16 (build/scratch/ui/v_akp1.py, v_akp2.py, over that 0x10C form): MW keeps a class object in
 * memory only as a BLOCK COPY's source or destination -- a pair passed BY VALUE to an inline insert
 * helper is built member-wise at one slot, copied bitwise (ld/sd) to the parameter's and read
 * member-wise from there (0x124, the target's size, 27 off: one bitwise copy too many) -- while the
 * target's pair at 80 is written and read member-wise only. Folded as well: the pair returned through
 * a reference local in the helper, bound to a const reference, a named value_type, the key by value
 * into a helper building the pair, a pair or value_type by value with a user copy constructor
 * (elided, then scalarised: 0xFC) */
void CSoftKeyboard::AddKeyProps(const CSkbKey &key, const CSkbRect &r)
{
    CSkbKeyProps *props = FindKeyProps(key);

    if (!props) {
        props = new CSkbKeyProps;
        m_keyProps.insert(SkbKeyPair(key, props));
        if (key.m_urow == 2)
            m_174 = true;
    }
    props->m_x = r.m_pos[0];
    props->m_y = r.m_pos[1];
    props->m_w = r.m_size[0];
    props->m_h = r.m_size[1];
}

/* a key's properties, or none (SOCOM 1's): the found branch first -- `i == end() ? 0 : ...` and
 * its if/return lay out a bne and a b, 8 bytes longer */
/* a bitmap loaded with a texture at a size and hung under a node, the node returned (the display
 * unit's, 0x395D50) */
zdb::CNode *SkbLoadBitmap(CBmpWithNode *bmp, zdb::CNode *parent, int w, int h, const char *tex,
                          zdb::CTextureRelocMgr *mgr);

/* the display unit's node for a keyboard, made by its name under the display (0x3978D0), and its
 * caret texture's name (0x397890) -- not written yet */
extern "C" zdb::CNode *func_003978D0(const CSaferStr &name);
extern "C" const char *func_00397890();
/* the mission's fonts rdr (zanim_menu.cpp's, SOCOM 1's) */
_zrdr *FetchMissionFontsRdr();

/* the keyboard prepared for display (0x38BAC0: SOCOM 1's PrepForDisplay, by its calls -- SOCOM II's
 * moves the node, the backgrounds' textures, the piece lists' textures and the caps' fonts here,
 * the key bitmaps into PrepKeyBitmaps): its node made, its two backgrounds' and every background
 * piece's texture prepared, the caps' fonts loaded, the four special key bitmaps loaded, rectangles
 * 3 and 4's bitmaps loaded and placed, and every key's props prepared.
 * Byte-exact since round 29 (open since round 27; the caps' font test the target's since the MSL
 * headers' round 31): the piece lists walked through two reference-returning accessors, the target
 * list `m_texLists[i]` at each use (CSkbTexLists::operator[]: MW strength-reduces the accessor's
 * `this + 0x184` as the induction's base, s0 stepping 12 -- a reference local, or `m_lists[i]`
 * spelled out, steps `this` and adds 0x184 in a register of its own) and the piece read
 * `m_sources.Row(c)[j]` inside the inner body (the row hoisted out of it as an invariant: the UI's
 * round-22 nested-accessor rule, the loop entered at its bottom test through a preheader after the
 * return -- a row reference taken before the loop rotates it); the caps' fonts through CSkbFonts'
 * conversion, as the caps are (the index added first, `addu v0,v0,s5`); rectangle 3's width and
 * height taken into locals ahead of func_00397890's call (the target holds them in s1 / s0 across
 * it -- read in the call, MW loads them after) */
void CSoftKeyboard::PrepForDisplay(zdb::CTextureRelocMgr *mgr, C2DFont *font)
{
    m_node = func_003978D0(m_name);
    m_17c = PrepTexture(m_background.c_str(), mgr);
    m_180 = PrepTexture(m_shiftBackground.c_str(), mgr);
    for (int i = 0; i < 4; i++) {
        m_texLists[i].clear();
        int n = m_sources.Row((unsigned char)i).size();

        for (int j = 0; j < n; j++)
            m_texLists[i].push_back(PrepTexture(m_sources.Row((unsigned char)i)[j].m_texture.c_str(), mgr));
    }
    for (int k = 0; k < 3; k++) {
        unsigned char c = k;
        CSaferStr &name = m_caps[c].m_texture;

        if (name.size())
            m_fonts[c].Load(FetchMissionFontsRdr(), name.c_str());
    }
    PrepKeyBitmaps(&m_1c0, &m_270, 1, "SkbRecipState0.tif", "SkbRecipState1.tif", mgr);
    PrepKeyBitmaps(&m_320, &m_3d0, 11, "JapWideKeyCap.tif", "JapNarrowKeyCap.tif", mgr);
    CSkbRect &r3 = m_rects[3];
    int w3 = r3.m_size[0];

    if (w3) {
        int h3 = r3.m_size[1];
        zdb::CNode *node = SkbLoadBitmap(&m_480, m_node, w3, h3, func_00397890(), mgr);

        m_480.Slot10(node);
        m_480.m_node->SetPosition((float)r3.m_pos[0], (float)r3.m_pos[1], 0.0f);
    }
    CSkbRect &r4 = m_rects[4];

    if (r4.m_size[0]) {
        zdb::CNode *node = SkbLoadBitmap(&m_530, m_node, r4.m_size[0], r4.m_size[1], 0, mgr);

        m_530.Slot10(node);
        m_530.m_node->SetPosition((float)r4.m_pos[0], (float)r4.m_pos[1], 0.0f);
    }
    CSkbKeyMap::iterator it;

    for (it = m_keyProps.begin(); it != m_keyProps.end(); ++it)
        (*it).second->PrepForDisplay(mgr, font, m_node);
}

/* two bitmaps of a key (row 1, the code given) loaded and placed, when the keyboard maps it: each
 * under the keyboard's node at the key's place and size, its node handed to it (0x38B8F0; the name
 * ours: PrepForDisplay's recipient key 1, its two states, and key 11, its wide and narrow caps).
 * The test is the find written out over a named key (its slot then the iterator's, above the two
 * later keys' temporaries: FindKeyProps there, or a temporary key, orders the slots otherwise),
 * the props found again for each bitmap through FindKeyProps into variables of their own (one
 * variable reassigned presets the second's null in the delay slot where the target gives each arm
 * its block) */
void CSoftKeyboard::PrepKeyBitmaps(CBmpWithNode *a, CBmpWithNode *b, unsigned char code, const char *texA,
                                   const char *texB, zdb::CTextureRelocMgr *mgr)
{
    CSkbKey key(1, code);
    CSkbKeyMap::iterator i = m_keyProps.find(key);
    CSkbKeyMap::iterator e = m_keyProps.end();

    if (i != e ? (*i).second : 0) {
        CSkbKeyProps *props = FindKeyProps(CSkbKey(1, code));
        zdb::CNode *node = SkbLoadBitmap(a, m_node, props->m_w, props->m_h, texA, mgr);

        node->SetPosition(props->m_x, props->m_y, 0.0f);
        a->Slot10(node);
        CSkbKeyProps *props2 = FindKeyProps(CSkbKey(1, code));
        zdb::CNode *node2 = SkbLoadBitmap(b, m_node, props2->m_w, props2->m_h, texB, mgr);

        node2->SetPosition(props2->m_x, props2->m_y, 0.0f);
        b->Slot10(node2);
    }
}

/* every key's props deleted, then the members (0x38CCA0; the UI lane's round 26: the map walked
 * through its iterator in the frame, ++ the tree's increment out of line). Byte-exact since round
 * 27: in the inlined ~CSkbLook the target tests each member array's address before its
 * __destroy_arr (`addiu a0,s2,224; beqz a0` for m_caps, `addiu a0,s2,36; beqz a0` for m_sources) --
 * each array a member of a class of its own (zui_skb.h's CSkbCapLooks and CSkbBgPiecesArr), whose
 * implicit destructor tests its `this`; a bare member array goes straight to __destroy_arr
 * (~CGameMenu's ActionItem array, untested in the target) and a user-declared inline ~CSkbLook
 * changes nothing */
CSoftKeyboard::~CSoftKeyboard()
{
    for (CSkbKeyMap::iterator it = m_keyProps.begin(); it != m_keyProps.end(); ++it)
        delete (*it).second;
}

/* FindKeyProps' height, no code: GetCurKeyProps stays too tall for its callers at this file's level (a modelling device: THE LEVEL, this file's end) */
static inline void SkbLevel1() {}
static inline void SkbLevel2() { SkbLevel1(); }
static inline void SkbLevel3() { SkbLevel2(); }
static inline void SkbLevel4() { SkbLevel3(); }
static inline void SkbLevel5() { SkbLevel4(); }
static inline void SkbLevel6() { SkbLevel5(); }

CSkbKeyProps *CSoftKeyboard::FindKeyProps(const CSkbKey &key)
{
    SkbLevel6();
    CSkbKeyMap::iterator i = m_keyProps.find(key);
    /* the end taken into a local: tested in the `!=` call's argument list it is checked a level
     * deeper, and inlined here into GetCurKeyProps it calls the tree's tail() out of line */
    CSkbKeyMap::iterator e = m_keyProps.end();

    if (i != e)
        return (*i).second;
    return 0;
}

/* A MODELLING DEVICE, a "Level 6, or 8?" witness, with `__MSL_POD_DTOR_ARGS` at this file's head (include/vector; the MSL headers round 40):
 * insert<vector<CSkbKey>> 0x38F7D0's temporary's teardown cuts the inner deleter's accessors at its leaves (0x38FDC0, 0x38FDB0), its destructor at pass 5.
 * FindKeyProps keeps its level-5 cut by a find two levels taller (SkbFind2 above: GetCurKeyProps stays too tall for SkbMoveAlong 0x38C130, whole in its own copy) */
#pragma inline_depth(7)
