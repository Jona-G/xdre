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
 * Description: controls the program.
*/

#include <vector>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <sstream>
#include <cstdlib>
#include "xdre.hpp"
#include "SDL.h"
#include "SDL_mouse.h"


//doom is booby trapped for c++ compilers so I don't really want to include any headers.
//Instead, copypaste and extern what we need and move rest (anything with dbooleans) to cstuff
//namespace {
enum skill_t {
    sk_none = -1,
    sk_baby = 0,
    sk_easy,
    sk_medium,
    sk_hard,
    sk_nightmare
};

enum gamestate_t {
    GS_LEVEL,
    GS_INTERMISSION,
    GS_FINALE,
    GS_DEMOSCREEN
};

enum complevel_t_e {
    doom_12_compatibility,
    doom_1666_compatibility,
    doom2_19_compatibility,
    ultdoom_compatibility,
    finaldoom_compatibility,
    dosdoom_compatibility,
    tasdoom_compatibility,
    boom_compatibility_compatibility,
    boom_201_compatibility,
    boom_202_compatibility,
    lxdoom_1_compatibility,
    mbf_compatibility,
    prboom_1_compatibility,
    prboom_2_compatibility,
    prboom_3_compatibility,
    prboom_4_compatibility,
    prboom_5_compatibility,
    prboom_6_compatibility,
    MAX_COMPATIBILITY_LEVEL,
    boom_compatibility = boom_201_compatibility,
    best_compatibility = prboom_6_compatibility,
};

enum buttoncode_t {
    BT_ATTACK         = 1,
    BT_USE            = 2,
    BT_SPECIAL        = 128,
    BT_SPECIALMASK    = 3,
    BT_CHANGE         = 4,
    BT_WEAPONMASK_OLD = (8+16+32),
    BT_WEAPONMASK     = (8+16+32+64),
    BT_WEAPONSHIFT    = 3,
    BTS_LOADGAME      = 0,
    BTS_PAUSE         = 1,
    BTS_SAVEGAME      = 2,
    BTS_RESTARTLEVEL  = 3,
    BTS_SAVEMASK      = (4+8+16),
    BTS_SAVESHIFT     = 2,
};

struct ticcmd_t {
    signed char forwardmove;
    signed char sidemove;
    signed short angleturn;
    short consistancy;
    unsigned char chatchar;
    unsigned char buttons;
    unsigned char lookfly;
    unsigned char arti;
    unsigned char inventory; // Hexen
};

extern "C" {
    #include "cstuff.h"
    void mainDoom(int argc, char** argv);
    void D_Display(void);
    void G_InitNew(int skill, int episode, int map, int prepare);
    unsigned char const* G_ReadDemoHeader(unsigned char const* demo_p, std::size_t size);
    void G_WriteDemoTiccmd(ticcmd_t const* cmd, FILE* file);
    void G_Ticker(void);
    void I_StartTic(void);
    void M_Ticker(void);
    void ST_Start(void);
    void HU_Start(void);
    void I_FinishUpdate(void);
    void G_WriteDemoFooter(FILE *file);
    void x_setPlayers(int console, int mask);
    void x_setHexenClasses(int p1, int p2, int p3, int p4);

    ticcmd_t netcmds[4];

    typedef enum {
        ga_nothing,
        ga_loadlevel,
        ga_newgame,
        ga_loadgame,
        ga_playdemo,
        ga_completed,
        ga_victory,
        ga_worlddone,
        ga_leavemap
    } gameaction_t;

    extern gameaction_t gameaction;

    extern gamestate_t gamestate;
    extern int leveltime;
    extern int consoleplayer;
    extern int compatibility_level; //complevel_t = int
    extern int longtics;
    extern int displayplayer;
    extern int gametic;
    extern int basetic;
    extern int demoplayback;
    extern int wipegamestate;
    int palette_ondamage;
    int palette_onbonus;
    int palette_onpowers;

    extern int thingID;
    extern int xThingInfo[9];

    extern int xSectorInfo[3];
    extern int secID;

    int xUseSuccess;
    int xDoneDamage;
    int xLineId;
    int xLineCrossed;
    int xLineVertexes[2][2];
} //extern "C"


extern "C" int heretic;
extern "C" int hexen;

unsigned char const* G_ReadDemoHeader(unsigned char const* demo_p, size_t size) {
    if (demo_p[0] >= 200) {
        return demo_p + 109; // Boom/MBF/DSDA Header
    } else if (demo_p[0] == 109 || demo_p[0] == 111 || demo_p[0] == 106 || demo_p[0] == 110) {
        return demo_p + 13;  // Vanilla Doom
    } else if (hexen) {
        return demo_p + 11;  // Vanilla Hexen
    } else {
        return demo_p + 7;   // Vanilla Heretic
    }
}

/*
 * xdre private stuff
 */
constexpr double X_PI = 3.14159265358979323846;

unsigned char* header;
std::size_t headerSize;
std::vector<ticcmd_t> tics[4];
std::vector<ticcmd_t>::iterator nextTic[4]; //I had a list before realising I may need random access
int savepointStyle;

// Global state to track the best attempt across recursive calls
static double g_bestScore = std::numeric_limits<double>::max();
static std::vector<std::pair<unsigned int, ticcmd_t>> g_bestTicCmds;
static std::vector<BruteTic> const* g_activeBruteTics = nullptr;

static unsigned long g_currentCombination = 0;
static unsigned long g_totalCombinations = 1;
static std::function<void(int)> const* g_progressCallback = nullptr;

void display();
bool loadReplay(unsigned char const* demo_p, std::size_t size);
unsigned char const* readTics(unsigned char const* start_p, std::size_t size);
void makeCmds();
void goForward(int numTics);
void goBack(int numTics);

void display() {
    if (gamestate == GS_LEVEL || gamestate == GS_INTERMISSION || gamestate == GS_FINALE) {
        D_Display();
    }
}

bool loadReplay(unsigned char const* demo_p, std::size_t size) {
    unsigned char const* tics_p = G_ReadDemoHeader(demo_p, size);
    if (!tics_p) return false;

    for (size_t i = 0; i + 11 < size; ++i) {
        if (demo_p[i] == 0x1D && std::memcmp(&demo_p[i+1], "COMPLEVEL", 9) == 0 && demo_p[i+10] == 0x00) {
            compatibility_level = std::atoi((const char*)&demo_p[i + 11]);
            break;
        }
    }

    if (headerSize != (tics_p - demo_p)) {
        delete[] header;
        headerSize = tics_p - demo_p;
        header = new unsigned char [headerSize];
    }
    std::memcpy(header, demo_p, headerSize);

    // Extract options so the internal engine knows exactly how many players to read
    int opts[28];
    xdre::getOptions(opts);

    if (header[0] >= 200) { // MBF/Boom
    	opts[1] = header[8] + 1; 
    	opts[2] = header[9];     
   	opts[3] = header[10];    
    	opts[8] = header[11];    
    	opts[9] = 0;             
    	opts[9] += header[12] << 0;
    	opts[9] += header[13] << 1;
    	opts[9] += header[14] << 2;
    	opts[9] += header[15] << 3;
    } else if (header[0] == 109 || header[0] == 111 || header[0] == 106 || header[0] == 110) { // 13-byte Doom
    	opts[1] = header[1] + 1;
    	opts[2] = header[2];
    	opts[3] = header[3];
    	opts[8] = header[8];     
    	opts[9] = 0;             
    	opts[9] += header[9] << 0;
    	opts[9] += header[10] << 1;
    	opts[9] += header[11] << 2;
    	opts[9] += header[12] << 3;
    } else if (hexen) { // 11-byte Native Hexen
        opts[1] = header[0] + 1;
        opts[2] = header[1];
        opts[3] = header[2];
        opts[8] = 0; 
        opts[9] = 0;
        opts[9] += header[3] << 0;
        opts[9] += header[4] << 1;
        opts[9] += header[5] << 2;
        opts[9] += header[6] << 3;
        
        x_setHexenClasses(header[7], header[8], header[9], header[10]);
    } else { // 7-byte Native Heretic
    	opts[1] = header[0] + 1;   
    	opts[2] = header[1];       
    	opts[3] = header[2];       
    	opts[8] = 0;               
    	opts[9] = 1;               
    	opts[9] += header[4] << 1; 
    	opts[9] += header[5] << 2; 
    	opts[9] += header[6] << 3; 
    }

    x_setPlayers(opts[8], opts[9]);

    x_clearMapSavepoints();
    x_clearUserSavepoint();
    for (int p = 0; p < 4; ++p) tics[p].clear();

    unsigned char const* demomarker_p = readTics(tics_p, size - headerSize);

    for (int p = 0; p < 4; ++p) nextTic[p] = std::begin(tics[p]);

    gametic = basetic = 0;
    displayplayer = consoleplayer;

    // Force Map Initialization
    G_InitNew(opts[1] - 1, opts[2], opts[3], 0);

    extern int wipegamestate;
    wipegamestate = gamestate;
    ST_Start();
    HU_Start();
    x_setSavepoint(1);

    // Execute exactly ONE tick so the timeline cleanly anchors to Tic 1
    goForward(1);
    display();

    return true;
}

unsigned char const* readTics(unsigned char const* start_p, std::size_t size) {
    unsigned char const* tic_p = start_p;
    bool is_longtics = false;

    if (hexen) {
        is_longtics = true; // Hexen vanilla is natively longtics
    } else if (heretic) {
        is_longtics = (header[3] & 0x10) != 0; 
    } else {
        is_longtics = (header[0] == 111 || header[0] >= 214);
    }

    // Failsafe to prevent infinite loops if no players are active
    bool any_player = false;
    for (int p = 0; p < 4; ++p) {
        if (playeringameGet(p)) any_player = true;
    }
    if (!any_player) return nullptr;

    while (*tic_p != 0x80 && (tic_p - start_p) < size) {
        for (int p = 0; p < 4; ++p) {
            if (!playeringameGet(p)) continue;

            ticcmd_t cmd = {};
            cmd.forwardmove = static_cast<signed char>(*tic_p++);
            cmd.sidemove = static_cast<signed char>(*tic_p++);
            
            if (hexen || (!heretic && is_longtics)) {
                // Hexen & Doom Longtics: Little-Endian
                unsigned char low  = *tic_p++;
                unsigned char high = *tic_p++;
                cmd.angleturn = (high << 8) | low;
            } else if (heretic && is_longtics) {
                // Heretic Longtics: Big-Endian
                unsigned char high = *tic_p++;
                unsigned char low  = *tic_p++;
                cmd.angleturn = (high << 8) | low;
            } else {
                cmd.angleturn = (*tic_p++) << 8;
            }
            
            cmd.buttons = *tic_p++;
            
            if (heretic || hexen) {
                cmd.lookfly = *tic_p++;
                cmd.arti = *tic_p++;
            }
            
            if (hexen) {
                cmd.inventory = *tic_p++; // The 8th byte!
            }

            tics[p].push_back(cmd);
        }
    }
    return *tic_p == 0x80 ? tic_p : nullptr;
}

void makeCmds() {
    for (int p = 0; p < 4; ++p) {
        if (!playeringameGet(p)) {
            continue;
        }
        if (nextTic[p] != std::end(tics[p])) {
            netcmds[p] = *nextTic[p]++;
        } else {
            netcmds[p] = {};
        }
	x_InjectTiccmd(p, netcmds[p].forwardmove, netcmds[p].sidemove, netcmds[p].angleturn, netcmds[p].buttons, netcmds[p].lookfly, netcmds[p].arti, netcmds[p].inventory);
    }
}

void goForward(int numTics) {
    if (numTics < 1 || (gamestate != GS_LEVEL && gamestate != GS_INTERMISSION && gamestate != GS_FINALE)) {
        return;
    }

    auto endCmd = std::end(tics[displayplayer]);
    auto dest = numTics + gametic;
    auto savepoint = x_getSavepointTic(gametic);
    auto doSaveTic = -1;
    if (dest - savepoint > 140) {
        doSaveTic = dest - 70;
        if (doSaveTic < gametic) {
            doSaveTic = gametic;
        }
    }

    while (numTics-- > 0 && (nextTic[displayplayer] != endCmd || gamestate == GS_INTERMISSION || gamestate == GS_FINALE)) {
        xUseSuccess = 0;
        xLineCrossed = 0;
        xDoneDamage = 0;

        if (savepointStyle == SpStyle::SP_AUTO
                && gametic > 1
                && savepoint != gametic
                && (leveltime == 1
                    || doSaveTic == gametic)) {
            x_setSavepoint(0);
        } else if (savepointStyle == SpStyle::SP_START
                && gametic > 1
                && savepoint != gametic
                && leveltime == 1) {
            x_setSavepoint(0);
        }

        makeCmds();
        x_Ticker();
        ++gametic;
    }
    xdre::setLinedefCheck(-1);
    xdre::setSectorCheck(-1);
    xdre::setThingCheck(-1);
}

//if numTics = 0, refreshes currenttic
void goBack(int numTics) {
    if (numTics < 0 || (gamestate != GS_LEVEL && gamestate != GS_INTERMISSION && gamestate != GS_FINALE)) {
        return;
    }

    auto oldTic = gametic;
    auto destTic = gametic - numTics;
    if (destTic < 1) {
		destTic = 1;
    }

    if (savepointStyle == SpStyle::SP_USER) {
        auto temp = x_getSavepointTic(gametic);
        destTic = destTic <= temp ? temp + 1 : destTic;
    }

    if (!x_loadSavepoint(destTic)) {
        gameaction = ga_nothing;
        gamestate = GS_LEVEL;

        for (int p = 0; p < 4; ++p) {
            nextTic[p] = std::begin(tics[p]);
            int safeAdvance = std::min((int)tics[p].size(), gametic);
            std::advance(nextTic[p], safeAdvance);
        }
        goForward(destTic - gametic);
    } else {
        x_clearMapSavepoints();
        x_clearUserSavepoint();
        gametic = 0;

        gameaction = ga_nothing;
        gamestate = GS_LEVEL;

	int saved_comp = compatibility_level;
	int saved_display = displayplayer;
        G_ReadDemoHeader(header, headerSize);
        compatibility_level = saved_comp;

        for (int p = 0; p < 4; ++p) {
            nextTic[p] = std::begin(tics[p]);
        }

	int opts[28];
        xdre::getOptions(opts);
        G_InitNew(opts[1] - 1, opts[2], opts[3], 0);
	displayplayer = saved_display;
	wipegamestate = gamestate;

        ST_Start();
        HU_Start();
        x_setSavepoint(1);

        goForward(destTic);
    }
}

bool bruteCheckDone(BruteCheck const& check) {
    if (!check.rngFunc(x_getRngIndex()))  return false;
    if (!check.damageFunc(xDoneDamage))   return false;
    if (!check.xPosFunc(xdre::getXPos())) return false;
    if (!check.yPosFunc(xdre::getYPos())) return false;
    if (!check.zPosFunc(xdre::getZPos())) return false;
    if (!check.xMomFunc(xdre::getXMom())) return false;
    if (!check.yMomFunc(xdre::getYMom())) return false;
    if (!check.speedFunc(xdre::getDistanceMoved())) return false;
    if (check.use && !xdre::getUseSuccess()) return false;
    if (check.thingFunc && !check.thingFunc()) return false;

    return true;
}

//recursive shit, will make you cry
bool bruteForceTics(std::vector<BruteTic>::const_iterator brute_it,
                    std::vector<BruteTic>::const_iterator bruteEnd_it,
                    BruteCheck const& bruteCheck,
                    bool const& abort) {
    auto bruteForward = [](int numTics) {
        if (numTics < 1) {
            return;
        }

        while (numTics-- > 0) {
            xUseSuccess = 0;
            xLineCrossed = 0;
            xDoneDamage = 0;

            makeCmds();
            //G_Ticker();
	    x_Ticker();
            ++gametic;
        }
    };

    int gameticOnEnter = gametic;
    auto bruteLoad = [gameticOnEnter, bruteForward]() {
        if (gametic == gameticOnEnter) {
            return;
        }
        int oldTic = gametic;
        if (!x_loadSavepoint(gametic + 1)) {
            // Safely recalculate the iterator position
            nextTic[displayplayer] = std::begin(tics[displayplayer]);
            int safeAdvance = std::min((int)tics[displayplayer].size(), gametic);
            std::advance(nextTic[displayplayer], safeAdvance);
        
            bruteForward(gameticOnEnter - gametic);
        } else {
            gametic = 0;

            int saved_comp = compatibility_level;
            G_ReadDemoHeader(header, headerSize);
            compatibility_level = saved_comp;

            for (int p = 0; p < 4; ++p) {
                nextTic[p] = std::begin(tics[p]);
            }
        }
    };

    auto const& bruteTic = *brute_it;

    for (auto turn : bruteTic.turnCmds) {
        if (bruteTic.turnsAreAngles) {
            if (!longtics) {
                nextTic[displayplayer]->angleturn = (xdre::getAngle(2) + turn - 128) << 8; // byte angles
            } else {
                nextTic[displayplayer]->angleturn = (xdre::getAngle(1) + turn); // longtics
            }
        } else {
            if (!longtics) {
                nextTic[displayplayer]->angleturn = turn << 8;
            } else {
                nextTic[displayplayer]->angleturn = turn; // okay, only fine angles (0-8191) matter, but I'm too lazy, sorry
            }
        }

        for (auto run : bruteTic.runCmds) {
            nextTic[displayplayer]->forwardmove = run;

            for (auto strafe : bruteTic.strafeCmds) {
                nextTic[displayplayer]->sidemove = strafe;

                nextTic[displayplayer]->buttons &= ~(BT_ATTACK|BT_USE);

                //wtf, close your eyes
                bool fire[2];
                int fireLen;
                if (bruteTic.fire < 0) { //no
                    fireLen = 1;
                    fire[0] = false;
                } else if (bruteTic.fire > 0) { //yes
                    fireLen = 1;
                    fire[0] = true;
                } else { //both
                    fireLen = 2;
                    fire[0] = false;
                    fire[1] = true;
                }

                for (int f = 0; f < fireLen; ++f) {
                    if (fire[f]) {
                        nextTic[displayplayer]->buttons |= BT_ATTACK;
                    } else {
                        nextTic[displayplayer]->buttons &= ~BT_ATTACK;
                    }

                    bool use[2];
                    int useLen;
                    if (bruteTic.use < 0) { // no
                        useLen = 1;
                        use[0] = false;
                    } else if (bruteTic.use > 0) { // yes
                        useLen = 1;
                        use[0] = true;
                    } else { // both
                        useLen = 2;
                        use[0] = false;
                        use[1] = true;
                    }

                    for (int u = 0; u < useLen; ++u) {
                        if (use[u]) {
                            nextTic[displayplayer]->buttons |= BT_USE;
                        } else {
                            nextTic[displayplayer]->buttons &= ~BT_USE;
                        }

                        //ok all tics are set
                        auto nextBrute_it = std::next(brute_it);
                        if (nextBrute_it != bruteEnd_it && nextBrute_it->tic <= bruteCheck.tic) {
                            bruteForward(nextBrute_it->tic - gametic);
                            if (bruteForceTics(nextBrute_it, bruteEnd_it, bruteCheck, abort)) {
                                return true;
                            } else if (abort) {
                                return false;
                            }
			} else {
                            bruteForward(bruteCheck.tic - gametic + 1);
                            
                            // Progress tracking
                            g_currentCombination++;
                            if (g_progressCallback && (*g_progressCallback) && (g_currentCombination % 1000 == 0)) {
                                int percent = (g_totalCombinations > 0) ? (g_currentCombination * 100 / g_totalCombinations) : 0;
                                (*g_progressCallback)(percent);
                            }

                            if (bruteCheckDone(bruteCheck)) {
                                return true;
                            } else {
                                // Record input combination if it yielded a better distance score
                                if (bruteCheck.scoreFunc) {
                                    double score = bruteCheck.scoreFunc();
                                    if (score < g_bestScore) {
                                        g_bestScore = score;
                                        g_bestTicCmds.clear();
                                        if (g_activeBruteTics) {
                                            for (auto const& bTic : *g_activeBruteTics) {
                                                g_bestTicCmds.push_back({bTic.tic, tics[displayplayer][bTic.tic]});
                                            }
                                        }
                                    }
                                }
                                if (abort) {
                                    return false;
                                }
                            }
                        }
                        bruteLoad();
                    } //use
                } //fire
            } //strafe
        } //run
    } //turn

    return false;
}

//get header size, for init() and changeOptions()
int getHeaderSize(void) {
    if (compatibility_level >= boom_compatibility_compatibility) return 109;
    return heretic ? 7 : 13;
}
//} //namespace


/*
 * xdre public
 */

void xdre::init(int argc, char** argv) {
    static bool done;
    if (done) return;

    std::vector<char*> new_argv(argv, argv + argc);
    char nosound_arg[] = "-nosound";
    new_argv.push_back(nosound_arg);
    
    mainDoom(new_argv.size(), new_argv.data());

    demoplayback = true;
    SDL_SetRelativeMouseMode(SDL_FALSE);
    SDL_CaptureMouse(SDL_FALSE);

    for (int p = 0; p < 4; ++p) {
        tics[p].resize(1000000, {});
        tics[p].resize(10, {});
    } //dumb, I know
    nextTic[0] = std::begin(tics[0]);
    for (int p = 1; p < 4; ++p) {
        tics[p].clear();
        nextTic[p] = std::end(tics[p]);
    }

    headerSize = getHeaderSize();
    header = new unsigned char [headerSize];
    x_initHeader(header);

    palette_onbonus = 0;
    palette_ondamage = 0;
    palette_onpowers = 0;

    savepointStyle = SpStyle::SP_START;

    int opts[28];
    xdre::getOptions(opts);
    G_InitNew(opts[1] - 1, opts[2], opts[3], 0);
    wipegamestate = gamestate;

    ST_Start();
    HU_Start();

    x_setSavepoint(1);

    goForward(1);
    display();
    
    done = true;
}

bool xdre::bruteForce(std::vector<BruteTic> bruteTics,
                      BruteCheck const& bruteCheck,
                      bool const& abort,
                      double& outBestScore,
                      std::function<void(int)> progressCallback) {
    std::sort(std::begin(bruteTics), std::end(bruteTics), [](BruteTic const& lhs, BruteTic const& rhs){return lhs.tic < rhs.tic;});
    int bruteStart = bruteTics.front().tic;
    int bruteEnd = bruteTics.back().tic;
    if (bruteStart < 0 || tics[displayplayer].size() - 1 < bruteEnd || bruteCheck.tic < bruteStart) {
        return false;
    }

    // Calculate total combinations for the progress bar
    g_totalCombinations = 1;
    for (const auto& bt : bruteTics) {
        int fLen = (bt.fire == 0) ? 2 : 1;
        int uLen = (bt.use == 0) ? 2 : 1;
        g_totalCombinations *= bt.turnCmds.size() * bt.runCmds.size() * bt.strafeCmds.size() * fLen * uLen;
    }
    g_currentCombination = 0;
    g_progressCallback = &progressCallback;

    x_clearMapSavepoints();
    x_clearUserSavepoint();

    gametic = 0;

    int saved_comp = compatibility_level;
    G_ReadDemoHeader(header, headerSize);
    compatibility_level = saved_comp;

    for (int p = 0; p < 4; ++p) {
        nextTic[p] = std::begin(tics[p]);
    }

    int destSavepoint = bruteStart;
    while (destSavepoint-- > 0) {
        makeCmds();
        //G_Ticker();
	x_Ticker();
        ++gametic;
    }

    if (gametic > 0) {
        if (gamestate == GS_LEVEL) {
            x_setSavepoint(1);
        } else {
            return false;
        }
    }

    xUseSuccess = 0;
    xLineCrossed = 0;
    xDoneDamage = 0;

    // Initialize best candidate state
    g_bestScore = std::numeric_limits<double>::max();
    g_bestTicCmds.clear();
    g_activeBruteTics = &bruteTics;

    bool foundExact = bruteForceTics(bruteTics.cbegin(), bruteTics.cend(), bruteCheck, abort);

    g_activeBruteTics = nullptr;
    g_progressCallback = nullptr;
    outBestScore = g_bestScore;

    if (foundExact) {
        goBack(0);
        display();
        return true;
    }

    if (abort) {
        x_clearMapSavepoints();
        x_clearUserSavepoint();
        goBack(0);
        goForward(1);
    } else {
        if (!g_bestTicCmds.empty()) {
            for (auto const& pair : g_bestTicCmds) {
                tics[displayplayer][pair.first] = pair.second;
            }
        }
        goBack(0);
        goForward(1);
    }

    display();
    return false;
}

void xdre::doSdlEvents() {
    I_StartTic();
    I_FinishUpdate();
}

bool xdre::save(std::FILE* file) {
    rewind(file);

    fwrite(header, sizeof header[0], headerSize, file);

    decltype(std::begin(tics[0])) iters[4] {
        std::begin(tics[0]),
        std::begin(tics[1]),
        std::begin(tics[2]),
        std::begin(tics[3]),
    };

    decltype(std::end(tics[0])) ends[4] {
        std::end(tics[0]),
        std::end(tics[1]),
        std::end(tics[2]),
        std::end(tics[3]),
    };

    ticcmd_t nulltic {};
    while (iters[0] != ends[0] ||
           iters[1] != ends[1] ||
           iters[2] != ends[2] ||
           iters[3] != ends[3]) {
        for (int p = 0; p < 4; ++p) {
            if (iters[p] != ends[p]) {
	        x_WriteTiccmd(iters[p]->forwardmove, iters[p]->sidemove, iters[p]->angleturn, iters[p]->buttons, iters[p]->lookfly, iters[p]->arti, iters[p]->inventory, file);
                ++iters[p];
            } else if(playeringameGet(p))
                x_WriteTiccmd(0, 0, 0, 0, 0, 0, 0, file);
        }
    }

    fputc(0x80, file);

    fputc(0x1D, file);
    std::fprintf(file, "COMPLEVEL");
    fputc(0x00, file);
    std::fprintf(file, "%d", compatibility_level);
    fputc(0x00, file);

//    G_WriteDemoFooter(file);

    return true;
}

bool xdre::load(std::FILE* file) {
    std::fseek(file, 0, SEEK_END);
    auto size = std::ftell(file);
    rewind(file);
    auto data = new unsigned char[size];
    std::fread(&data[0], sizeof data[0], size, file);

    bool ret = loadReplay(data, size);

//    G_ReadDemoFooter(file);

    delete[] data;
    return ret;
}

void xdre::setSavepoint() {
    if (!x_setSavepoint(1)) {
        goForward(1);
        display();
    }
}

void xdre::unsetSavepoint() {
    x_clearUserSavepoint();
    if (savepointStyle == SpStyle::SP_AUTO) {
        savepointStyle = SpStyle::SP_START;
    }
    goBack(0);
    display();
}

void xdre::seekDemo(int numTics) {
    if (numTics < 0) {
        goBack(-numTics);
    } else {
        goForward(numTics);
    }
    display();
}

void xdre::copyTic() {
    auto tic = std::prev(nextTic[displayplayer]);
    if (tic == std::end(tics[displayplayer])) {
        return;
    }

    tics[displayplayer].emplace(nextTic[displayplayer], *tic);
    goForward(1);
    display();
}

void xdre::copyTicX(int val) {
    auto tic = std::prev(nextTic[displayplayer]);
    if (tic == std::end(tics[displayplayer])) {
        return;
    }

    for (int i = 0; i < val; i++) {
        tics[displayplayer].emplace(nextTic[displayplayer], *tic);
        goForward(1);
    }
    display();
}

void xdre::deleteTic() {
    auto tic = std::prev(nextTic[displayplayer]);
    if (tic == std::end(tics[displayplayer])) {
        return;
    }

    if(!tics[displayplayer].size()) {
        return;
    }
    tics[displayplayer].erase(tic);
    goBack(0);
    display();
}

void xdre::deleteTicX(int val) {
    auto tic = std::prev(nextTic[displayplayer]);
    if (tic == std::end(tics[displayplayer])) {
        return;
    }
    for (int i = 0; i < val; i++) {
        if (!tics[displayplayer].size()) {
            return;
        }
        tics[displayplayer].erase(tic);
        goBack(1); //goBack(0) crashes
    }
    display();
}

void xdre::newTic() {
    tics[displayplayer].emplace(nextTic[displayplayer], ticcmd_t{});
    goForward(1);
    display();
}

void xdre::hardReset() {
    int current = gametic;
    if (current <= 1) return;

    x_clearMapSavepoints();
    x_clearUserSavepoint();
    
    gametic = 0;
    int saved_comp = compatibility_level;
    int saved_display = displayplayer;
    G_ReadDemoHeader(header, headerSize);
    compatibility_level = saved_comp;

    for (int p = 0; p < 4; ++p) {
        nextTic[p] = std::begin(tics[p]);
    }

    int opts[28];
    xdre::getOptions(opts);
    G_InitNew(opts[1] - 1, opts[2], opts[3], 0);

    displayplayer = saved_display;
    wipegamestate = gamestate;
    ST_Start();
    HU_Start();
    x_setSavepoint(1);

    goForward(current);
    display();
}

void xdre::spawnMobjAtPlayer(int type) {
    x_SpawnMobjAtPlayer(type);
    display(); // Instantly draw the spawned item to the screen
}

void xdre::changePlayerView(unsigned int plr) {
    if (plr < 1 || plr > 4) {
        return;
    } else if (!playeringameGet(plr - 1)) {
        return;
    } else if (displayplayer == plr - 1) {
        return;
    } else if (gamestate != GS_LEVEL) {
        return;
    }
    displayplayer = plr - 1;

    ST_Start();
    HU_Start();
    display();
}

void xdre::toggleBlood() {
    palette_onbonus ^= 1;
    palette_ondamage ^= 1;
    palette_onpowers ^= 1;

    ST_Start();
    HU_Start();
    display();
}

void xdre::toggleFire() {
    std::prev(nextTic[displayplayer])->buttons ^= BT_ATTACK;
    goBack(0);
    display();
}

void xdre::toggleUse() {
    std::prev(nextTic[displayplayer])->buttons ^= BT_USE;
    goBack(0);
    display();
}

void xdre::changeWeapon(char wpn) {
    auto tic = std::prev(nextTic[displayplayer]);
    tic->buttons &= ~(BT_CHANGE | BT_WEAPONMASK);

    //adjust wpn < 9 if game has more guns
    if (wpn > 0 && wpn < 10) {
        tic->buttons |= BT_CHANGE;
        tic->buttons |= (wpn - 1) << BT_WEAPONSHIFT;
    }

    goBack(0);
    display();
}

void xdre::getOptions(int options[]) {
    x_getOptions(options); // Fetch dynamic engine globals (friction, rng, etc.)
    
    if (!header) return;

    // Override the volatile variables with the strict starting conditions from the demo header!
    if (header[0] >= 200) { // MBF/Boom format
        options[1] = header[8] + 1; 
        options[2] = header[9];     
        options[3] = header[10];    
        options[8] = header[11];    
        options[9] = 0;             
        options[9] += header[12] << 0;
        options[9] += header[13] << 1;
        options[9] += header[14] << 2;
        options[9] += header[15] << 3;
    } else if (header[0] == 109 || header[0] == 111 || header[0] == 106 || header[0] == 110) { // 13-byte format
        options[1] = header[1] + 1;
        options[2] = header[2];
        options[3] = header[3];
        options[8] = header[8];     
        options[9] = 0;             
        options[9] += header[9] << 0;
        options[9] += header[10] << 1;
        options[9] += header[11] << 2;
        options[9] += header[12] << 3;
    } else { // 7-byte Native Heretic format
        options[1] = header[0] + 1;   
        options[2] = header[1];       
        options[3] = header[2];       
        options[8] = 0;               
        options[9] = 1;               
        options[9] += header[4] << 1; 
        options[9] += header[5] << 2; 
        options[9] += header[6] << 3; 
    }
}

void xdre::changeOptions(int options[]) {
    x_changeOptions(options);
    headerSize = getHeaderSize();
    delete[] header;
    header = new unsigned char [headerSize];
    x_initHeader(header);
    goBack(0);
    display();

}

void xdre::transpose(bool direction, char mode) {
    if (mode > 2) {
        return;
    }
    signed char sidemove = std::prev(nextTic[displayplayer])->sidemove;
    if (sidemove == -128) {
        sidemove = -127;
    }
    signed char forwardmove = std::prev(nextTic[displayplayer])->forwardmove;
    if (!direction) {
        if (mode != 1) {
            std::prev(nextTic[displayplayer])->forwardmove = -sidemove;
            std::prev(nextTic[displayplayer])->sidemove = forwardmove;
            }
        if (mode != 2) std::prev(nextTic[displayplayer])->angleturn += 64 << 8;
    } else {
        if (mode != 1) {
            std::prev(nextTic[displayplayer])->forwardmove = sidemove;
            std::prev(nextTic[displayplayer])->sidemove = -forwardmove;
            }
        if (mode != 2) std::prev(nextTic[displayplayer])->angleturn -= 64 << 8;
    }
    goBack(0);
    display();
}

void xdre::run(signed char val) {
    if (val == -128) {
        val = -127;
    }
    std::prev(nextTic[displayplayer])->forwardmove = val;
    goBack(0);
    display();
}

void xdre::strafe(signed char val) {
    std::prev(nextTic[displayplayer])->sidemove = val;
    goBack(0);
    display();
}

void xdre::turn(signed short val) {
    if (!longtics) {
        std::prev(nextTic[displayplayer])->angleturn = val << 8;
    } else {
        std::prev(nextTic[displayplayer])->angleturn = val;
    }
    goBack(0);
    display();
}

int turnstep = 1;
void xdre::setTurnStep(int step) {turnstep = step;}

void xdre::turnStepLeft() {
    if (!longtics) {
        std::prev(nextTic[displayplayer])->angleturn += turnstep << 8;
    } else {
        std::prev(nextTic[displayplayer])->angleturn += turnstep;
    }
    goBack(0);
    display();
}

void xdre::turnStepRight() {
    if (!longtics) {
        std::prev(nextTic[displayplayer])->angleturn -= turnstep << 8;
    } else {
        std::prev(nextTic[displayplayer])->angleturn -= turnstep;
    }
    goBack(0);
    display();
}

void xdre::setSavepointStyle(int style) {
    if (savepointStyle == style) {
        return;
    }
    savepointStyle = style;
    if (savepointStyle == SpStyle::SP_USER) {
        x_clearMapSavepoints();
    }
}

std::string xdre::getTicString(unsigned int n) {
    if (n >= tics[displayplayer].size()) {
        return "";
    }

    int divisor; //ok
    if (longtics) {
        divisor = 1;
    } else {
        divisor = 256;
    }
    std::stringstream ss;
    ticcmd_t const& tic = tics[displayplayer][n];

    if (tic.forwardmove > 0) {
        ss << " MF" << +tic.forwardmove;
    } else if(tic.forwardmove < 0) {
        ss << " MB" << -tic.forwardmove;
    }

    if (tic.sidemove > 0) {
        ss << " SR" << +tic.sidemove;
    } else if(tic.sidemove < 0) {
        ss << " SL" << -tic.sidemove;
    }

    if (tic.angleturn > 0) {
        ss << " TL" << (tic.angleturn / divisor);
    } else if(tic.angleturn < 0) {
        ss << " TR" << -(tic.angleturn / divisor);
    }

    if (tic.buttons & BT_ATTACK) {
        ss << " F";
    }

    if (tic.buttons & BT_USE) {
        ss << " U";
    }

    if (tic.buttons & BT_CHANGE) {
        ss << " G" << (((tic.buttons & BT_WEAPONMASK) >> BT_WEAPONSHIFT) + 1);
    }

    if (tic.lookfly != 0) ss << " L" << (int)tic.lookfly;
    if (tic.arti != 0) ss << " A" << (int)tic.arti;
    if (tic.inventory != 0) ss << " I" << (int)tic.inventory;
    if (tic.buttons & 32) ss << " J";

    std::string str = ss.str();
    return str.empty() ? " WT" : str;
}

unsigned int xdre::getTiclistSize() {
    return tics[displayplayer].size();
}

int xdre::getRngIndex() {
    return x_getRngIndex();
}

double xdre::getXPos() {
    return x_getXPos();
}

double xdre::getYPos() {
    return x_getYPos();
}

double xdre::getZPos() {
    return x_getZPos();
}

double xdre::getXDist() {
    return x_getXPos() - x_getPrevXPos();
}

double xdre::getYDist() {
    return x_getYPos() - x_getPrevYPos();
}

double xdre::getZDist() {
    return x_getZPos() - x_getPrevZPos();
}

double xdre::getXMom() {
    return x_getXMom();
}

double xdre::getYMom() {
    return x_getYMom();
}

double xdre::getDistanceMoved() {
    auto dx = xdre::getXDist();
    auto dy = xdre::getYDist();
    return std::sqrt(dx * dx + dy * dy);
}

double xdre::getDirectionMoved() {
    auto dx = xdre::getXDist();
    auto dy = xdre::getYDist();
    //std::isnan(angle) doesn't seem to work
    if (!dx && !dy) {
        return 0;
    }
    auto angle = std::atan(dx / dy) * 180 / X_PI - 90; //zero is not west anymore
    angle = dy >= 0 ? -angle : -angle + 180;
    return angle;
}

double angle_divisor = 1;
void xdre::setAngleType(int type) {
    x_setAngleType(type);
}

unsigned short xdre::getAngle(short type) {
    return x_getAngle(type); // 1 is longtics, 2 is byte angles (intended for brute force)
}

bool xdre::getUseSuccess() {
    return xUseSuccess ? true : false;
}

void xdre::setLinedefCheck(int linedef) {
    x_setLinedefCheck(linedef);
}

bool xdre::getLinedefCrossed() {
    return xLineCrossed ? true : false;
}

double xdre::getLinedefVertex(int v, int xy) {
    if (xLineId == -1 || v < 0 || v > 1 || xy < 0 || xy > 1) {
        return 0;
    }
    return xLineVertexes[v][xy] / static_cast<double>(FRACUNIT);
}

void xdre::setSectorCheck(int sector) {
    x_setSectorCheck(sector);
}

double xdre::getSectorInfo(int field) {
    if (secID == -1 || field < 0 || field > 2) {
        return 0;
    }
    if (field > 1) {
        return xSectorInfo[field]; //0 and 1 are floor/ceiling height, 2 is effect/special
    }
    return xSectorInfo[field] / static_cast<double>(FRACUNIT);
}

void xdre::setThingCheck(int thing) {
    x_setThingCheck(thing);
}

double xdre::getThingInfo(int field) {
    if (thingID == -1 || field < 0 || field > 8) {
        return 0;
    }
    if (field < 4) {
        return xThingInfo[field] / static_cast<double>(FRACUNIT);
    }
    return xThingInfo[field]; //0-2 are x, y, z, 3 is radius
}

double xdre::getDistanceFromLine() {
    if (xLineId == -1) {
        return 0;
    }

    struct {
        double x;
        double y;
    } PA, AB, PX, v1, v2;

    double dist;
    double t;
    v1.x = getLinedefVertex(0, 0);
    v1.y = getLinedefVertex(0, 1);
    v2.x = getLinedefVertex(1, 0);
    v2.y = getLinedefVertex(1, 1);
    // dist = |PX| = |PA + tAB| = |PA + AB * (-PA.AB) / |AB|^2|
    PA.x = v1.x - x_getXPos();
    PA.y = v1.y - x_getYPos();
    AB.x = v2.x - v1.x;
    AB.y = v2.y - v1.y;

    t = -PA.x * AB.x + -PA.y * AB.y;
    t /= AB.x * AB.x + AB.y * AB.y;

    PX.x = PA.x + t * AB.x;
    PX.y = PA.y + t * AB.y;

    dist = std::sqrt(PX.x * PX.x + PX.y * PX.y);
    if (((v2.y - v1.y) / (v2.x - v1.x)) * (x_getXPos() - v1.x) + v1.y < x_getYPos()) {
        return -dist;
    }
    return dist;
}

int xdre::getDoneDamage() {
    return xDoneDamage;
}

float xdre::getTime() {
    return leveltime / 35.0;
}

unsigned int xdre::getCurrentTic() {
    return gametic > 0 ? gametic - 1 : 0;
}

unsigned int xdre::getSavepointTic() {
    return x_getSavepointTic(gametic);
}

int xdre::getSavepointStyle() {
    return savepointStyle;
}

bool xdre::getBlood() {
    return palette_ondamage ? true : false;
}

int xdre::getCurrentStrafe(int i, int listLength) {
    return std::prev(nextTic[displayplayer]-listLength+i+1)->sidemove;
}

int xdre::getCurrentRun(int i, int listLength) {
    return std::prev(nextTic[displayplayer]-listLength+i+1)->forwardmove;
}

int xdre::getCurrentTurn(int i, int listLength) {
    return std::prev(nextTic[displayplayer]-listLength+i+1)->angleturn;
}


std::pair<size_t, std::vector<std::pair<double, double>>> xdre::runUseGridScanner(double startX, double endX, double startY, double endY, double step, bool stopOnFirst, bool const& abort, std::function<void(size_t)> progressCallback) {
    std::vector<std::pair<double, double>> successfulCoords;
    size_t totalChecks = 0;

    if (gamestate != GS_LEVEL) {
        return {totalChecks, successfulCoords};
    }

    // Save the pristine game state
    x_setSavepoint(1);
    int currentTic = gametic;

    double actualStartX = std::min(startX, endX);
    double actualEndX = std::max(startX, endX);
    double actualStartY = std::min(startY, endY);
    double actualEndY = std::max(startY, endY);

    for (double x = actualStartX; x <= actualEndX; x += step) {
        for (double y = actualStartY; y <= actualEndY; y += step) {
            if (abort) break;

            totalChecks++;
            
            if (x_TestUseAt(x, y) == 1) {
                successfulCoords.push_back({x, y});
                
                // Fix: Pass currentTic + 1 so x_getSavepointIndex evaluates X < X+1 (true)
                x_loadSavepoint(currentTic + 1);

                if (stopOnFirst) {
                    break;
                }
            }

            // Report progress every 10,000 checks
            if (progressCallback && (totalChecks % 10000 == 0)) {
                progressCallback(totalChecks);
            }
        }
        
        if (abort || (stopOnFirst && !successfulCoords.empty())) {
            break;
        }
    }

    // Unconditionally restore the state at the end to wipe away any RNG/Blockmap leaks
    x_loadSavepoint(currentTic + 1);

    return {totalChecks, successfulCoords};
}

std::vector<xdre::LineDefCoords> xdre::getMapLines() {
    std::vector<xdre::LineDefCoords> result;
    if (gamestate != GS_LEVEL) return result;
    
    int count = x_GetNumLines();
    result.reserve(count);
    for (int i = 0; i < count; i++) {
        double x1, y1, x2, y2;
        x_GetLineCoords(i, &x1, &y1, &x2, &y2);
        result.push_back({x1, y1, x2, y2});
    }
    return result;
}

xdre::GlideSolution xdre::findLeastMomentumEscape(
        double base_x, double base_y, double max_offset, double coord_step,
        double target_bound, int axis, int dir, double angle_deg,
        int mom_dir_x, int mom_dir_y, int tics, bool allowTurbo,
        bool const& abort, std::function<void(size_t)> progressCallback) {

    GlideSolution best = {false, 9999.0, 9999.0, 0.0, 0.0, 0.0, 0.0, 0, 0};
    double lowest_total_mom = 9999.0;
    
    if (gamestate != GS_LEVEL) return best;

    // Hard engine wipe backup
    x_setSavepoint(1);
    int currentTic = gametic;

    unsigned int start_angle = (unsigned int)(angle_deg * 11930464.7111);
    size_t totalChecks = 0;

    for (double dx = -max_offset; dx <= max_offset; dx += coord_step) {
        for (double dy = -max_offset; dy <= max_offset; dy += coord_step) {
            if (abort) break;

            for (double test_mom = 0.0; test_mom <= 50.0; test_mom += 0.125) {
                if (test_mom >= lowest_total_mom) break; // Optimization

                std::vector<int> strafes = {0, 40, -40, 50, -50}; 
                std::vector<int> runs = {50};
                
                if (allowTurbo) { 
                    strafes.push_back(127); strafes.push_back(-127); 
                    runs.push_back(127);
                }

                for (int run : runs) {
                    for (int strafe : strafes) {
                        double start_momx = test_mom * mom_dir_x;
                        double start_momy = test_mom * mom_dir_y;
                        
                        auto result = x_SimulateGlide(base_x + dx, base_y + dy, start_momx, start_momy, start_angle, tics, run, strafe, target_bound, axis, dir);
                        totalChecks++;

                        if (result.escaped) {
                            lowest_total_mom = test_mom;
                            best = {true, start_momx, start_momy, base_x + dx, base_y + dy, result.final_x, result.final_y, run, strafe};
                        }
                    }
                }
            }
            if (progressCallback && (totalChecks % 5000 == 0)) progressCallback(totalChecks);
        }
        if (abort) break;
    }

    x_loadSavepoint(currentTic + 1);
    return best;
}

bool xdre::isLevelActive() {
    return (gamestate == GS_LEVEL || gamestate == GS_INTERMISSION || gamestate == GS_FINALE);
}

void xdre::changeArti(char arti) {
    std::prev(nextTic[displayplayer])->arti = arti;
    goBack(0);
    display();
}

void xdre::changeInventory(char inv) {
    std::prev(nextTic[displayplayer])->inventory = inv;
    goBack(0);
    display();
}

void xdre::toggleJump() {
    std::prev(nextTic[displayplayer])->buttons ^= 32; // Hexen natively assigns Jump to 0x20
    goBack(0);
    display();
}

void xdre::getHexenClasses(int classes[4]) {
    if (hexen && header) {
        for (int i=0; i<4; i++) classes[i] = header[7+i];
    } else {
        for (int i=0; i<4; i++) classes[i] = 0;
    }
}

void xdre::changeHexenClasses(int classes[4]) {
    if (hexen && header) {
        for (int i=0; i<4; i++) header[7+i] = classes[i];
        ::x_setHexenClasses(classes[0], classes[1], classes[2], classes[3]);

        goBack(0);
        display();
    }
}

void xdre::changeLook(char look) {
    std::prev(nextTic[displayplayer])->lookfly = look;
    goBack(0);
    display();
}

std::vector<xdre::PlayerMapData> xdre::getPlayers() {
    std::vector<xdre::PlayerMapData> res;
    for (int i = 0; i < 4; i++) {
        double x, y, mx, my, rad, ang;
        if (x_GetPlayerInfo(i, &x, &y, &mx, &my, &rad, &ang)) {
            res.push_back({x, y, mx, my, rad, ang});
        }
    }
    return res;
}