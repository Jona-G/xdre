/*
 * This file is part of XDRE.
 *
 * XDRE is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * XDRE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with XDRE.  If not, see <http://www.gnu.org/licenses/>.
 *
 * Этот файл — часть XDRE.
 *
 * XDRE — свободная программа: вы можете перераспространять её и/или
 * изменять её на условиях Стандартной общественной лицензии GNU в том виде,
 * в каком она была опубликована Фондом свободного программного обеспечения;
 * либо версии 2 лицензии, либо (по вашему выбору) любой более поздней
 * версии.
 *
 * XDRE распространяется в надежде, что она будет полезной,
 * но БЕЗО ВСЯКИХ ГАРАНТИЙ; даже без неявной гарантии ТОВАРНОГО ВИДА
 * или ПРИГОДНОСТИ ДЛЯ ОПРЕДЕЛЕННЫХ ЦЕЛЕЙ. Подробнее см. в Стандартной
 * общественной лицензии GNU.
 *
 * Вы должны были получить копию Стандартной общественной лицензии GNU
 * вместе с этой программой. Если это не так, см.
 * <http://www.gnu.org/licenses/>.
 *
 * Description: C stuff.
*/

#include <string.h>
#include "cstuff.h"
#include "doomtype.h"
#include "doomstat.h"
#include "m_random.h"
#include "d_player.h"
#include "g_game.h"
#include "lprintf.h"
#include "p_saveg.h"
#include "p_map.h"
#include "p_mobj.h"
#include "r_main.h"
#include "s_sound.h"
#include "s_advsound.h"

#include "stdio.h"
#include "p_tick.h"

#include "p_setup.h"

#define COMP_NUM 28
#define MAXPLAYERS 4
int basetic = 0;

extern void RecalculateDrawnSubsectors(void); // g_game.c
extern int totalleveltimes; // g_game.c
extern dboolean setsizeneeded; // r_main.c
extern byte* savebuffer; // g_game.c

extern int numsectors; // p_setup.c 
extern sector_t* sectors; 
int secID;
int xSectorInfo[3];

int thingID;
int xThingInfo[9];

extern int wipegamestate;
extern int numlines;
extern line_t* lines;
extern int xLineId;
extern int xLineCrossed;
extern int xLineVertexes[2][2];

extern void P_UseLines(player_t* player);
extern void P_UnsetThingPosition(mobj_t* thing);
extern void P_SetThingPosition(mobj_t* thing);
extern void R_SmoothPlaying_Reset(void* player);

extern int xUseSuccess;
extern int netgame;

extern int numthings;
extern mobj_t** mobj_ptrs;
extern dboolean P_CheckSight(mobj_t* t1, mobj_t* t2);

float angles = 16384.0;

typedef struct {
    int tic;
    byte* save;
} xSavepoint_t;

#define MAXSSP 100
static xSavepoint_t savepoints[MAXSSP]; //autosavepoint at 0

int playeringameGet(int plr) {
    if (plr < 0 || plr > 3)
        return 0;

    return playeringame[plr];
}

void playeringameSet(int plr, int val) {
    if (plr < 0 || plr > 3)
        return;

    playeringame[plr] = val == 0 ? 0 : 1;
}

void x_setLinedefCheck(int linedef) {
    int i;
    if (linedef == -1)
        linedef = xLineId;

    xLineId = -1;
    for (int i = 0; i < numlines; ++i) {
        if (linedef == lines[i].iLineID) {
            xLineId = lines[i].iLineID;
            xLineVertexes[0][0] = lines[i].v1->x;
            xLineVertexes[0][1] = lines[i].v1->y;
            xLineVertexes[1][0] = lines[i].v2->x;
            xLineVertexes[1][1] = lines[i].v2->y;
            break;
        }
    }
    if (xLineId == -1) {
        xLineVertexes[0][0] = 0;
        xLineVertexes[0][1] = 0;
        xLineVertexes[1][0] = 0;
        xLineVertexes[1][1] = 0;
    }
}

void x_setSectorCheck(int sector) {
    int i;
    if (sector == -1)
        sector = secID;

    secID = -1;

    for (i = 0; i < numsectors; ++i) {
        if (sector == sectors[i].iSectorID) {
            secID = sectors[i].iSectorID;
            xSectorInfo[0] = sectors[i].floorheight;
            xSectorInfo[1] = sectors[i].ceilingheight;
            xSectorInfo[2] = sectors[i].special;
            break;
        }
    }
    if (secID == -1) {
        for (i = 0; i < 3; ++i)
            xSectorInfo[i] = 0;
    }
}

//mobj_ptrs is in src/prboom-plus/src/p_setup.c
void x_setThingCheck(int index) {
    if (index == -1)
        index = thingID;

    thingID = -1;

    // Ensure the index is within bounds and the array exists
    if (index >= 0 && index < numthings && mobj_ptrs != NULL && mobj_ptrs[index] != NULL) {
        mobj_t* target = mobj_ptrs[index];
        int is_active = 0;
        mobj_t* th;
        
        // Check if the item is physically still in the map's linked sector list
        if (target->subsector && target->subsector->sector) {
            th = target->subsector->sector->thinglist;
            while (th) {
                if (th == target) {
                    is_active = 1;
                    break;
                }
                th = th->snext;
            }
        }

        // If it was found in the list, it hasn't been picked up yet
        if (is_active) {
            thingID = index;
            xThingInfo[0] = target->x;
            xThingInfo[1] = target->y;
            xThingInfo[2] = target->z;
            xThingInfo[3] = target->radius;
            xThingInfo[4] = target->tics; //state tic counter
            xThingInfo[5] = target->health;
            xThingInfo[6] = target->reactiontime;
            xThingInfo[7] = target->threshold;

            if (gamestate == GS_LEVEL && players[displayplayer].mo != NULL) {
                xThingInfo[8] = P_CheckSight(target, players[displayplayer].mo) ? 1 : 0;
            } else {
                xThingInfo[8] = 0;
            }

        } else {
            // It was unlinked (picked up or destroyed)! Force everything to 0.
            thingID = index;
            for (int i = 0; i < 9; ++i) {
                xThingInfo[i] = 0;
            }
        }
    } else {
        // Out of bounds or array missing
        for (int i = 0; i < 9; ++i) {
            xThingInfo[i] = 0;
        }
    }
}

int x_getRngIndex(void) {
    return rng.rndindex;
}

double x_getXPos(void) {
    if (gamestate != GS_LEVEL || !players[displayplayer].mo)
        return 0;
    return players[displayplayer].mo->x / (double)FRACUNIT;
}

double x_getYPos(void) {
    if (gamestate != GS_LEVEL || !players[displayplayer].mo)
        return 0;
    return players[displayplayer].mo->y / (double)FRACUNIT;
}

double x_getZPos(void) {
    if (gamestate != GS_LEVEL || !players[displayplayer].mo)
        return 0;
    return players[displayplayer].mo->z / (double)FRACUNIT;
}

double x_getPrevXPos(void) {
    if (gamestate != GS_LEVEL || !players[displayplayer].mo)
        return 0;
    return players[displayplayer].mo->PrevX / (double)FRACUNIT;
}

double x_getPrevYPos(void) {
    if (gamestate != GS_LEVEL || !players[displayplayer].mo)
        return 0;
    return players[displayplayer].mo->PrevY / (double)FRACUNIT;
}

double x_getPrevZPos(void) {
    if (gamestate != GS_LEVEL || !players[displayplayer].mo)
        return 0;
    return players[displayplayer].mo->PrevZ / (double)FRACUNIT;
}

double x_getXMom(void) {
    if (gamestate != GS_LEVEL || !players[displayplayer].mo)
        return 0;
    return players[displayplayer].mo->momx / (double)FRACUNIT;
}

double x_getYMom(void) {
    if (gamestate != GS_LEVEL || !players[displayplayer].mo)
        return 0;
    return players[displayplayer].mo->momy / (double)FRACUNIT;
}

void x_setAngleType(int type) { //moved from xdre.cpp because of accuracy
    switch (type) {
        case 0: angles = 16384.0; break; //longtics
        case 1: angles = 2048.0; break; //fine angles
        case 2: angles = 90.0; break; //degrees
        case 3: angles = 64.0; break; //byte angles
    }
}

unsigned int x_getAngle(short type) {
    if (gamestate != GS_LEVEL || !players[displayplayer].mo)
        return 0;
//zero is east, the values increase anti-clockwise. Also changed to unsigned
    return players[displayplayer].mo->angle * (angles / ANG90);
}

/*
1.  comp_telefrag     = 1
2.  comp_dropoff      = 2
3.  comp_vile         = 4
4.  comp_pain         = 8
5.  comp_skull        = 16
6.  comp_blazing      = 32
7.  comp_doorlight    = 64
8.  comp_model        = 128
9.  comp_god          = 256
10. comp_falloff      = 512
11. comp_floors       = 1024
12. comp_skymap       = 2048
13. comp_pursuit      = 4096
14. comp_doorstuck    = 8192
15. comp_staylift     = 16384
16. comp_zombie       = 32768
17. comp_stairs       = 65536
18. comp_infcheat     = 131072
19. comp_zerotags     = 262144
20. comp_moveblock    = 524288
21. comp_respawn      = 1048576
22. comp_sound        = 2097152
23. comp_666          = 4194304
24. comp_soul         = 8388608
25. comp_maskedanim   = 16777216
26. comp_ouchface     = 33554432
27. comp_maxhealth    = 67108864
28. comp_translucency = 134217728
I don't think this will be useful, but you can always add flags below.
1.  monsters_remember     = 1
2.  variable_friction     = 2
3.  weapon_recoil         = 4
4.  allow_pushers         = 8
5.  player_bobbing        = 16
6.  demo_insurance        = 32
7.  monster_infighting    = 64
8.  monster_backing       = 128
9.  monster_avoid_hazards = 256
10. monster_friction      = 512
11. help_friends          = 1024
12. dog_jumping           = 2048
13. monkeys               = 4096
*/

int x_GetCompatibility(void) {
    int compatflags = 0;
    for (int i = 0; i < COMP_NUM; i++) {
        compatflags += comp[i] << i; //no need for 4 extra values yet
    }
    return compatflags;
}

void x_SetCompatibility(int compatflags) {
    for (int i = 0; i < COMP_NUM; i++)
        comp[i] = compatflags & (1 << i);
}

dboolean x_longtics = 0; //avoid demo errors
dboolean usedHeader = false;

//get options, for HeaderDialog
void x_getOptions(int options[]) {
    options[0] = compatibility_level;
    options[1] = gameskill + 1;
    options[2] = gameepisode;
    options[3] = gamemap;
    options[4] = deathmatch;
    options[5] = respawnparm;
    options[6] = fastparm;
    options[7] = nomonsters;
    options[8] = consoleplayer;
    options[9] = 0; //Players
    for (int i = 0; i < 4; i++) {
        options[9] += playeringameGet(i) << i;
    }
    options[10] = monsters_remember; //didn't really want bit flags here
    options[11] = variable_friction;
    options[12] = weapon_recoil;
    options[13] = allow_pushers;
    options[14] = player_bobbing;
    options[15] = demo_insurance;
    options[16] = rngseed;
    options[17] = monster_infighting;
    options[18] = dogs;
    options[19] = distfriend;
    options[20] = monster_backing;
    options[21] = monster_avoid_hazards;
    options[22] = monster_friction;
    options[23] = help_friends;
    options[24] = dog_jumping;
    options[25] = monkeys;
    options[26] = x_GetCompatibility();
    options[27] = longtics;
}

//set
void x_changeOptions(int options[]) {
    dboolean players[4];
    int lastplayer;
    int playercount = 0;

    int old_displayplayer = displayplayer;

    compatibility_level = options[0];
    gameskill     = options[1] - 1;
    gameepisode   = options[2];
    gamemap       = options[3];
    deathmatch    = options[4];
    respawnparm   = options[5];
    fastparm      = options[6];
    nomonsters    = options[7];
    consoleplayer = options[8];

    for (int i = 0; i < 4; i++) {
        players[i] = options[9] & (1 << i);
        playeringameSet(i, players[i]);
        if (players[i]) {
            lastplayer = i;
	    playercount++;
	}
    }
    netgame = (playercount > 1 || deathmatch);

    if (players[old_displayplayer]) {
        displayplayer = old_displayplayer; // Keep user's chosen perspective
    } else if (players[consoleplayer]) {
        displayplayer = consoleplayer;     // Fallback to recording console
    } else {
        displayplayer = consoleplayer = lastplayer; // Absolute fallback
    }

    monsters_remember     = options[10];
    variable_friction     = options[11];
    weapon_recoil         = options[12];
    allow_pushers         = options[13];
    player_bobbing        = options[14];
    demo_insurance        = options[15];
    rngseed               = options[16];
    monster_infighting    = options[17];
    dogs                  = options[18];
    distfriend            = options[19];
    monster_backing       = options[20];
    monster_avoid_hazards = options[21];
    monster_friction      = options[22];
    help_friends          = options[23];
    dog_jumping           = options[24];
    monkeys               = options[25];
    x_SetCompatibility(options[26]);
    x_longtics            = options[27];
    longtics              = x_longtics;
    usedHeader            = true;
}

unsigned char const* G_ReadDemoHeader(unsigned char const* demo_p, size_t size) {
    if (hexen) return demo_p + 19;
    if (heretic) return demo_p + 11;
    
    if (demo_p[0] < 200) {
        return demo_p + 13;  
    } else {
        return demo_p + 109; 
    }
}

#define MIN_MAXPLAYERS 32
void x_initHeader(unsigned char* demo_p) { 
    int i;

    if (hexen) {
        *demo_p++ = gameskill;
        *demo_p++ = gameepisode;
        *demo_p++ = gamemap;
        
        *demo_p = 1; // Assume Player 1 exists
        if (respawnparm) *demo_p |= 0x20;
        if (longtics) *demo_p |= 0x10;
        if (nomonsters) *demo_p |= 0x02;
        demo_p++;

        *demo_p++ = (PlayerClass[0] > 0) ? PlayerClass[0] - 1 : 0; 
        
        for (i = 1; i < 4; i++) {
            *demo_p++ = playeringame[i];
            *demo_p++ = (PlayerClass[i] > 0) ? PlayerClass[i] - 1 : 0; 
        }
        for (i = 4; i < 8; i++) {
            *demo_p++ = 0; // Mask
            *demo_p++ = 0; // Class
        }
        return;
    } 
    
    if (heretic) {
        *demo_p++ = gameskill;
        *demo_p++ = gameepisode;
        *demo_p++ = gamemap;
        
        *demo_p = 1; 
        if (respawnparm) *demo_p |= 0x20; 
        if (longtics) *demo_p |= 0x10; 
        if (nomonsters) *demo_p |= 0x02; 
        demo_p++;
        
        for (i = 1; i < 4; i++) {
            *demo_p++ = playeringame[i];
        }
        // Pad the remaining 4 players to match DSDA-Doom's g_maxplayers (8)
        for (i = 4; i < 8; i++) {
            *demo_p++ = 0;
        }
        return;
    }

    /* cph - 3 demo record formats supported: MBF+, BOOM, and Doom v1.9 */
    if (mbf_features) {
        unsigned char v = 0;
        switch(compatibility_level) {
            case mbf_compatibility: v = 203; break;
            case prboom_2_compatibility: v = 210; break;
            case prboom_3_compatibility: v = 211; break;
            case prboom_4_compatibility: v = 212; break;
            case prboom_5_compatibility: v = 213; break;
            case prboom_6_compatibility: v = 214; longtics = 1; break;
            default: 
                v = 214; 
                longtics = 1; 
                break;
        }
        *demo_p++ = v;
        *demo_p++ = 0x1d;
        *demo_p++ = 'M';
        *demo_p++ = 'B';
        *demo_p++ = 'F';
        *demo_p++ = 0xe6;
        *demo_p++ = '\0';
        *demo_p++ = 0;
        *demo_p++ = gameskill;
        *demo_p++ = gameepisode;
        *demo_p++ = gamemap;
        *demo_p++ = deathmatch;
        *demo_p++ = consoleplayer;

        demo_p = G_WriteOptions(demo_p); 

        for (i=0; i<MAXPLAYERS; i++) {
            *demo_p++ = playeringame[i];
        }
        for (; i<32; i++) {
            *demo_p++ = 0;
        }
    } else if (compatibility_level >= boom_compatibility_compatibility) { 
        byte v = 0, c = 0; 
        switch (compatibility_level) {
            case boom_compatibility_compatibility: v = 202, c = 1; break;
            case boom_201_compatibility: v = 201; c = 0; break;
            case boom_202_compatibility: v = 202, c = 0; break;
            default: 
                v = 202; 
                c = 0; 
                break;
        }
        *demo_p++ = v;
        *demo_p++ = 0x1d;
        *demo_p++ = 'B';
        *demo_p++ = 'o';
        *demo_p++ = 'o';
        *demo_p++ = 'm';
        *demo_p++ = 0xe6;
        *demo_p++ = c;
        *demo_p++ = gameskill;
        *demo_p++ = gameepisode;
        *demo_p++ = gamemap;
        *demo_p++ = deathmatch;
        *demo_p++ = consoleplayer;

        demo_p = G_WriteOptions(demo_p); 

        for (i=0; i<MAXPLAYERS; i++) {
            *demo_p++ = playeringame[i];
        }
        for (; i<32; i++) {
            *demo_p++ = 0;
        }
    } else { 
        unsigned char v = 109;
        if (!usedHeader) {
            longtics = 0;
        } else {
            longtics = x_longtics;
        }
        if (longtics) {
            v = 111;
        } else {
            switch (compatibility_level) {
                case doom_1666_compatibility: v = 106; break;
                case tasdoom_compatibility: v = 110; break;
            }
        }
        *demo_p++ = v;
        *demo_p++ = gameskill;
        *demo_p++ = gameepisode;
        *demo_p++ = gamemap;
        *demo_p++ = deathmatch;
        *demo_p++ = respawnparm;
        *demo_p++ = fastparm;
        *demo_p++ = nomonsters;
        *demo_p++ = consoleplayer;
        for (i=0; i<4; i++) { 
            *demo_p++ = playeringame[i];
        }
    }
}

void x_clearMapSavepoints(void) {
    int i;
    for (i = 1; i < MAXSSP; ++i) {
        free(savepoints[i].save);
        savepoints[i].save = NULL;
        savepoints[i].tic = 0;
    }
}

void x_clearUserSavepoint() {
    free(savepoints[0].save);
    savepoints[0].save = NULL;
    savepoints[0].tic = 0;
}

static int x_getSavepointIndex(int dest) {
    int index = -1;
    int savetic = 0;
    int map = gamemap;

    if (map > MAXSSP-1)
        map = MAXSSP-1;

    if (savepoints[0].save && savepoints[0].tic < dest) {
        index = 0;
        savetic = savepoints[0].tic;
    }

    for (; map > 0; --map) {
        if (savetic < savepoints[map].tic && savepoints[map].tic < dest) {
            index = map;
            break;
        }
    }

    return index;
}

int x_getSavepointTic(int dest) {
    int index = x_getSavepointIndex(dest);
    if (index < 0)
        return 0;
    return savepoints[index].tic;
}

extern void P_InitSaveBuffer(void);
extern void P_FreeSaveBuffer(void);
extern void dsda_ArchiveAll(void);
extern void dsda_UnArchiveAll(void);
extern void G_AfterLoad(void);
extern byte* savebuffer;
extern byte* save_p;

int x_setSavepoint(int isUserSave) {
    int map = gamemap;

    if (map < 0 || map > MAXSSP-1 || gamestate != GS_LEVEL || gameaction != ga_nothing)
        return 1;

    if (leveltime != 1 || isUserSave != 0)
        map = 0;

    if (savepoints[map].save) {
        free(savepoints[map].save);
        savepoints[map].save = NULL;
    }

    P_InitSaveBuffer();

    // Store minimum viable parameters to securely reload the map
    *save_p++ = gameskill;
    *save_p++ = gameepisode;
    *save_p++ = gamemap;

    memcpy(save_p, &leveltime, sizeof(leveltime)); save_p += sizeof(leveltime);
    memcpy(save_p, &totalleveltimes, sizeof(totalleveltimes)); save_p += sizeof(totalleveltimes);
    *save_p++ = (gametic - basetic) & 255;

    // Dump DSDA-Doom's entire map state into the memory buffer
    dsda_ArchiveAll();
    
    *save_p++ = 0xe6;

    // Cache the buffer
    size_t size = save_p - savebuffer;
    savepoints[map].save = malloc(size);
    memcpy(savepoints[map].save, savebuffer, size);
    savepoints[map].tic = gametic;

    P_FreeSaveBuffer();
    save_p = savebuffer = NULL;
    return 0;
}

int x_loadSavepoint(int dest) {
    int map = x_getSavepointIndex(dest);

    if (map < 0 || !savepoints[map].save)
        return 1;

    if (map != 0)
        x_clearUserSavepoint();

    // Point the engine's read pointer directly at our cached memory buffer!
    savebuffer = savepoints[map].save;
    save_p = savebuffer;
    
    gametic = savepoints[map].tic;
    gameaction = ga_nothing;

    gameskill = *save_p++;
    gameepisode = *save_p++;
    gamemap = *save_p++;

    int saved_display = displayplayer;
    G_InitNew(gameskill, gameepisode, gamemap, 0);
    displayplayer = saved_display;
    wipegamestate = gamestate;

    memcpy(&leveltime, save_p, sizeof(leveltime)); save_p += sizeof(leveltime);
    memcpy(&totalleveltimes, save_p, sizeof(totalleveltimes)); save_p += sizeof(totalleveltimes);
    basetic = gametic - *save_p++;

    // Restore DSDA-Doom's map state from the memory buffer
    dsda_UnArchiveAll();

    if (*save_p != 0xe6) {
        save_p = savebuffer = NULL;
        return 1;
    }

    G_AfterLoad();
    save_p = savebuffer = NULL;
    return 0;
}

int x_TestUseAt(double test_x, double test_y) {
    if (gamestate != GS_LEVEL) return 0;
    
    player_t *player = &players[displayplayer];
    mobj_t *mo = player->mo;

    // Backup
    fixed_t old_x = mo->x;
    fixed_t old_y = mo->y;

    // Unlink the player from their current physical sector and blockmap
    P_UnsetThingPosition(mo);

    // Move to the test coordinate
    mo->x = (fixed_t)(test_x * FRACUNIT);
    mo->y = (fixed_t)(test_y * FRACUNIT);

    // Relink the player into the new sector and blockmap so P_UseLines sees them
    P_SetThingPosition(mo);

    // Test the button press
    xUseSuccess = 0;
    P_UseLines(player);
    int success = xUseSuccess;

    // Unlink, restore original coordinates, and relink back
    P_UnsetThingPosition(mo);
    mo->x = old_x;
    mo->y = old_y;
    P_SetThingPosition(mo);

    return success;
}

int x_GetNumLines(void) {
    return numlines;
}

void x_GetLineCoords(int index, double* v1x, double* v1y, double* v2x, double* v2y) {
    if (index < 0 || index >= numlines) return;
    *v1x = lines[index].v1->x / (double)FRACUNIT;
    *v1y = lines[index].v1->y / (double)FRACUNIT;
    *v2x = lines[index].v2->x / (double)FRACUNIT;
    *v2y = lines[index].v2->y / (double)FRACUNIT;
}

extern void P_PlayerThink(player_t *player);

GlideResult_t x_SimulateGlide(double start_x, double start_y, double start_momx, double start_momy, 
                              unsigned int start_angle, int tics, int run_cmd, int strafe_cmd, 
                              double target_bound, int axis, int dir) {
    GlideResult_t result = {0, 0, 0, 0, 0};
    if (gamestate != GS_LEVEL) return result;

    player_t *player = &players[displayplayer];
    mobj_t *mo = player->mo;

    // 1. Hard Backup to isolate memory
    player_t backup_player = *player;
    mobj_t backup_mobj = *mo;

    // 2. Unlink from world
    P_UnsetThingPosition(mo);

    // 3. Force ghost coordinates & momentum
    mo->x = (fixed_t)(start_x * FRACUNIT);
    mo->y = (fixed_t)(start_y * FRACUNIT);
    mo->momx = (fixed_t)(start_momx * FRACUNIT);
    mo->momy = (fixed_t)(start_momy * FRACUNIT);
    mo->angle = start_angle;

    // 4. Relink into test sector
    P_SetThingPosition(mo);

    // 5. Tick isolated physics
    int i;
    for (i = 0; i < tics; i++) {
        player->cmd.forwardmove = run_cmd;
        player->cmd.sidemove = strafe_cmd;
        player->cmd.angleturn = 0;
        player->cmd.buttons = 0; // Prevent accidental firing/using
        P_PlayerThink(player); 
    }

    // 6. Evaluate Result
    result.final_x = mo->x / (double)FRACUNIT;
    result.final_y = mo->y / (double)FRACUNIT;
    result.final_momx = mo->momx / (double)FRACUNIT;
    result.final_momy = mo->momy / (double)FRACUNIT;

    double final_val = (axis == 0) ? result.final_x : result.final_y;
    if (dir > 0 && final_val > target_bound) result.escaped = 1;
    if (dir < 0 && final_val < target_bound) result.escaped = 1;

    // 7. Instant Clean Restore
    P_UnsetThingPosition(mo);
    *player = backup_player;
    *mo = backup_mobj;
    P_SetThingPosition(mo);

    return result;
}


void x_SpawnMobjAtPlayer(int type) {
    if (gamestate != GS_LEVEL) return;
    
    mobj_t *mo = players[displayplayer].mo;
    if (!mo) return;

    // Spawn the entity exactly at the player's XYZ coordinates
    // (The engine's collision detection will automatically let the player pick it up on the next tic)
    P_SpawnMobj(mo->x, mo->y, mo->z, (mobjtype_t)type);
}

void x_InjectTiccmd(int player_idx, signed char forwardmove, signed char sidemove, short angleturn, unsigned char buttons, unsigned char lookfly, unsigned char arti) {
    memset(&players[player_idx].cmd, 0, sizeof(players[player_idx].cmd));
    
    players[player_idx].cmd.forwardmove = forwardmove;
    players[player_idx].cmd.sidemove = sidemove;

    if (!longtics) {
        angleturn = (((angleturn + 128) >> 8) << 8);
    }
    players[player_idx].cmd.angleturn = angleturn;

    players[player_idx].cmd.buttons = buttons;
    players[player_idx].cmd.lookfly = lookfly;
    players[player_idx].cmd.arti = arti;
}

extern void P_PlayerThink(player_t *player);
extern void P_Ticker(void);
extern void ST_Ticker(void);
extern void HU_Ticker(void);

// Expose the Heretic-specific variables
extern int heretic;
extern void SB_Ticker(void);
extern void IN_Ticker(void);

// Expose state transition functions
extern void G_DoCompleted(void);
extern void G_DoWorldDone(void);
extern void F_StartFinale(void);
extern void G_DoTeleportNewMap(void);
extern void WI_Ticker(void);
extern void F_Ticker(void);

extern int demoplayback;

void x_Ticker(void) {
    extern int g_MaxInterceptCount;
    extern int g_InterceptedThingsCount;
    g_MaxInterceptCount = 0;
    g_InterceptedThingsCount = 0;

    extern int g_MaxInterceptX;
    extern int g_MaxInterceptY;
    g_MaxInterceptX = 0;
    g_MaxInterceptY = 0;

    if (gameaction != ga_nothing) {
        gameaction_t action = gameaction;
        gameaction = ga_nothing;

        int saved_demo = demoplayback;
        demoplayback = 0; 

        switch (action) {
            case ga_completed:  
                G_DoCompleted(); 
                break;
            case ga_worlddone:  
                G_DoWorldDone(); 
                break;
            case ga_victory:    
                F_StartFinale(); 
                break;
            case ga_leavemap:   
                G_DoTeleportNewMap(); 
                break;
            default:            
                break;
        }

        demoplayback = saved_demo;
    }

    if (gamestate == GS_LEVEL) {
        P_Ticker();
        if (heretic || hexen) {
            SB_Ticker();
            IN_Ticker();
        } else {
            ST_Ticker();
            HU_Ticker();
        }
    } else if (gamestate == GS_INTERMISSION) {
        WI_Ticker();
    } else if (gamestate == GS_FINALE) {
        F_Ticker();
    }

    wipegamestate = gamestate;
}


extern int longtics;

void x_WriteTiccmd(signed char forwardmove, signed char sidemove, short angleturn, unsigned char buttons, unsigned char lookfly, unsigned char arti, void* file) {
    FILE* f = (FILE*)file;

    fputc((unsigned char)forwardmove, f);
    fputc((unsigned char)sidemove, f);

    // DSDA-Doom natively uses Little-Endian for all longtics
    if (!longtics) {
        fputc((angleturn + 128) >> 8, f);
    } else {
        fputc(angleturn & 0xFF, f);
        fputc((angleturn >> 8) & 0xFF, f);
    }

    fputc(buttons, f);

    if (heretic || hexen) {
        fputc(lookfly, f);
        fputc(arti, f);
    }
}

int x_GetPlayerInfo(int idx, double* x, double* y, double* momx, double* momy, double* radius, double* angle_rad) {
    if (idx < 0 || idx > 3 || !playeringame[idx] || gamestate != GS_LEVEL || !players[idx].mo) return 0;
    
    *x = players[idx].mo->x / (double)FRACUNIT;
    *y = players[idx].mo->y / (double)FRACUNIT;
    *momx = players[idx].mo->momx / (double)FRACUNIT;
    *momy = players[idx].mo->momy / (double)FRACUNIT;
    *radius = players[idx].mo->radius / (double)FRACUNIT;
    
    // Convert Binary Angle Measurement (BAM) to radians (360 degrees = 4294967296)
    *angle_rad = players[idx].mo->angle * (3.14159265358979323846 / 2147483648.0);
    return 1;
}

void x_setPlayers(int console, int mask) {
    int i;
    int lastplayer = 0;
    int playercount = 0;

    consoleplayer = displayplayer = console;
    
    for (i = 0; i < 4; i++) {
        playeringame[i] = (mask & (1 << i)) ? 1 : 0;
        if (playeringame[i]) {
            lastplayer = i;
            playercount++;
        }
    }
    
    netgame = (playercount > 1 || deathmatch);
    
    // Failsafe: if consoleplayer is invalid, switch to the last active player
    if (!playeringame[consoleplayer]) {
        displayplayer = consoleplayer = lastplayer;
    }
}

void x_setHexenClasses(int p1, int p2, int p3, int p4) {
    if (hexen) {
        PlayerClass[0] = p1 + 1;
        PlayerClass[1] = p2 + 1;
        PlayerClass[2] = p3 + 1;
        PlayerClass[3] = p4 + 1;
    }
}


static mobj_t* current_enemy = NULL;
static int current_sector_idx = 0;

void x_ResetEnemyIterator(void) {
    current_sector_idx = 0;
    current_enemy = numsectors > 0 ? sectors[0].thinglist : NULL;
}

int x_GetNextEnemy(double* x, double* y, double* radius, double* angle_rad) {
    while (current_sector_idx < numsectors) {
        while (current_enemy) {
            mobj_t* mo = current_enemy;
            current_enemy = mo->snext;
            
            // Exclude players, include only alive enemies
            if (!mo->player && (mo->flags & MF_COUNTKILL) && mo->health > 0) {
                *x = mo->x / (double)FRACUNIT;
                *y = mo->y / (double)FRACUNIT;
                *radius = mo->radius / (double)FRACUNIT;
                *angle_rad = mo->angle * (3.14159265358979323846 / 2147483648.0);
                return 1;
            }
        }
        current_sector_idx++;
        if (current_sector_idx < numsectors) {
            current_enemy = sectors[current_sector_idx].thinglist;
        }
    }
    return 0;
}


extern int g_MaxInterceptCount;
extern int g_InterceptedThingsCount;
extern void* g_InterceptedThings[256];

int x_getMaxInterceptCount(void) { return g_MaxInterceptCount; }
int x_getInterceptCount(void) { return g_InterceptedThingsCount; }
void x_getInterceptData(int index, int* type, double* x, double* y) {
    if (index < 0 || index >= g_InterceptedThingsCount) return;
    mobj_t* mo = (mobj_t*)g_InterceptedThings[index];
    *type = mo->type;
    *x = mo->x / (double)FRACUNIT;
    *y = mo->y / (double)FRACUNIT;
}

extern int g_MaxInterceptX;
extern int g_MaxInterceptY;

void x_getMaxInterceptCoords(double* x, double* y) {
    *x = (double)g_MaxInterceptX / 65536.0;
    *y = (double)g_MaxInterceptY / 65536.0;
}