// AP: the item table at boot (include/ap/item_data.h). Ported from TTYDAP
// rel/source/init/OWR.cpp (ApplyItemDataTablePatches): the partners, the AP item and the mod's key items get their
// names, help texts and icons; the key items are renamed by what they open; prices are rescaled; and the seed's
// badge BP, badge FP and partner-move FP options shuffle or reroll those costs with the game's generator seeded
// from the seed (APSettings.musicSeed, as the music shuffle), the game's own sequence put back afterwards.

#include "ap/item_data.h"
#include "ap/icons.h"
#include "ap/item_names.h"
#include "ap/messages.h"
#include "ap/state.h"
#include "battle/battle_database_common.h"
#include "data/item_data.h"
#include "icon_ids.h"
#include "mario/mario_pouch.h"
#include "system.h"
#include "win/win_party.h"

#define ITEM_DATA_BADGES 89      // POWER_JUMP and the 88 badges after it
#define PARTNER_COUNT_WIN 7 // winPartyDt
#define PARTNER_MOVES 3     // each partner's moves after the first (waza[1..3])

// MSL rand.c
void srand(unsigned long seed);
unsigned long ap_randGetSeed(void); // AP_MOD

/** A cost from 0 to 6 with the weights 1, 2, 4, 4, 4, 3, 2 (5, 10, 20, 20, 20, 15, 10 %). */
static s8 randBellCost(void) {
    static const s32 cum[7] = {1, 3, 7, 11, 15, 18, 20};
    s32 r = irand(20);
    s32 i;

    for (i = 0; i < 7; i++) {
        if (r < cum[i]) {
            return (s8)i;
        }
    }
    return 6; // unreachable, defensive
}

static void prices(void) {
    s32 i;
    s32 divisor;

    itemDataTable[ITEM_WHACKA_BUMP].sell_price = 30;

    for (i = ITEM_POWER_JUMP; i < ITEM_TYPE_MAX; i++) {
        if (itemDataTable[i].sell_price >= 250) {
            divisor = 6;
        } else if (itemDataTable[i].sell_price >= 100) {
            divisor = 4;
        } else {
            divisor = 2;
        }
        itemDataTable[i].sell_price = ((itemDataTable[i].sell_price / divisor + 2) / 5) * 5;
        itemDataTable[i].buy_price = itemDataTable[i].discount_price = itemDataTable[i].sell_price * 2;
    }
}

static void keyRenames(void) {
    itemDataTable[ITEM_PLANE_CURSE].name = ap_planeModeName;
    itemDataTable[ITEM_PLANE_CURSE].description = ap_planeModeDescription;
    itemDataTable[ITEM_PAPER_CURSE].name = ap_paperModeName;
    itemDataTable[ITEM_PAPER_CURSE].description = ap_paperModeDescription;
    itemDataTable[ITEM_TUBE_CURSE].name = ap_tubeModeName;
    itemDataTable[ITEM_TUBE_CURSE].description = ap_tubeModeDescription;
    itemDataTable[ITEM_BOAT_CURSE].name = ap_boatModeName;
    itemDataTable[ITEM_BOAT_CURSE].description = ap_boatModeDescription;

    itemDataTable[ITEM_ELEVATOR_KEY_0x1A].name = ap_elevatorKeyStationName;
    itemDataTable[ITEM_CARD_KEY_0x1D].name = ap_cardKey1Name;
    itemDataTable[ITEM_CARD_KEY_0x1E].name = ap_cardKey2Name;
    itemDataTable[ITEM_CARD_KEY_0x1F].name = ap_cardKey3Name;
    itemDataTable[ITEM_CARD_KEY_0x20].name = ap_cardKey4Name;
    itemDataTable[ITEM_PALACE_KEY_0x26].name = ap_palaceKeyTowerName;
    itemDataTable[ITEM_ELEVATOR_KEY_0x1B].name = ap_elevatorKey1Name;
    itemDataTable[ITEM_ELEVATOR_KEY_0x1C].name = ap_elevatorKey2Name;
    itemDataTable[ITEM_STATION_KEY_0x18].name = ap_stationKey1Name;
    itemDataTable[ITEM_STATION_KEY_0x19].name = ap_stationKey2Name;
    itemDataTable[ITEM_STORAGE_KEY_0x12].name = ap_storageKey1Name;
    itemDataTable[ITEM_STORAGE_KEY_0x13].name = ap_storageKey2Name;
    itemDataTable[ITEM_BLACK_KEY_0x21].name = ap_blackKeyPlaneName;
    itemDataTable[ITEM_BLACK_KEY_0x22].name = ap_blackKeyPaperName;
    itemDataTable[ITEM_BLACK_KEY_0x23].name = ap_blackKeyTubeName;
    itemDataTable[ITEM_BLACK_KEY_0x24].name = ap_blackKeyBoatName;

    // Progressive items
    itemDataTable[ITEM_BOOTS].name = ap_progressiveBootsName;
    itemDataTable[ITEM_HAMMER].name = ap_progressiveHammerName;
}

static void badgeBpCosts(u8 mode) {
    s8 costs[ITEM_DATA_BADGES];
    s32 slots[ITEM_DATA_BADGES];
    s32 validCount;
    s32 i, j;
    s8 c;

    switch (mode) {
        case 1: // shuffle the non-zero costs among their badges
            validCount = 0;
            for (i = 0; i < ITEM_DATA_BADGES; i++) {
                c = itemDataTable[ITEM_POWER_JUMP + i].bp_cost;
                if (c != 0) {
                    costs[validCount] = c;
                    slots[validCount] = i;
                    validCount++;
                }
            }
            for (i = validCount - 1; i > 0; i--) {
                j = irand(i + 1);
                c = costs[i];
                costs[i] = costs[j];
                costs[j] = c;
            }
            for (i = 0; i < validCount; i++) {
                itemDataTable[ITEM_POWER_JUMP + slots[i]].bp_cost = costs[i];
            }
            break;
        case 2: // a random cost for each badge that has one
            for (i = 0; i < ITEM_DATA_BADGES; i++) {
                if (itemDataTable[ITEM_POWER_JUMP + i].bp_cost != 0) {
                    itemDataTable[ITEM_POWER_JUMP + i].bp_cost = randBellCost();
                }
            }
            break;
        default:
            break;
    }
}

static void badgeFpCosts(u8 mode) {
    s8 fpCosts[ITEM_DATA_BADGES];
    s32 slots[ITEM_DATA_BADGES];
    s32 validCount;
    s32 i, j;
    s8 c;
    BattleWeapon* wp;

    // The badges' vanilla FP costs, for their menu descriptions (ap_messages_Search rewrites the cost they state)
    for (i = 0; i < ITEM_DATA_BADGES && i < AP_BADGE_FP_COUNT; i++) {
        wp = itemDataTable[ITEM_POWER_JUMP + i].battle_params;
        ap_badgeVanillaFp[i] = wp ? (s8)wp->baseFpCost : 0;
    }
    switch (mode) {
        case 1:
            validCount = 0;
            for (i = 0; i < ITEM_DATA_BADGES; i++) {
                wp = itemDataTable[ITEM_POWER_JUMP + i].battle_params;
                if (wp && wp->baseFpCost != 0) {
                    fpCosts[validCount] = (s8)wp->baseFpCost;
                    slots[validCount] = i;
                    validCount++;
                }
            }
            for (i = validCount - 1; i > 0; i--) {
                j = irand(i + 1);
                c = fpCosts[i];
                fpCosts[i] = fpCosts[j];
                fpCosts[j] = c;
            }
            for (i = 0; i < validCount; i++) {
                wp = itemDataTable[ITEM_POWER_JUMP + slots[i]].battle_params;
                wp->baseFpCost = (u8)fpCosts[i];
            }
            break;
        case 2:
            for (i = 0; i < ITEM_DATA_BADGES; i++) {
                wp = itemDataTable[ITEM_POWER_JUMP + i].battle_params;
                if (wp && wp->baseFpCost != 0) {
                    wp->baseFpCost = (u8)randBellCost();
                }
            }
            break;
        default:
            break;
    }
}

/** The partners' moves after their first (the mod's partnerBattleWeaponArr[i * 4 + j], j = 1..3: the waza tables
 *  in winPartyDt order). */
static void partnerFpCosts(u8 mode) {
    s8 fpCosts[PARTNER_COUNT_WIN * PARTNER_MOVES];
    s32 slotP[PARTNER_COUNT_WIN * PARTNER_MOVES];
    s32 slotW[PARTNER_COUNT_WIN * PARTNER_MOVES];
    s32 validCount;
    s32 i, j;
    s8 c;
    BattleWeapon* wp;

    switch (mode) {
        case 1:
            validCount = 0;
            for (i = 0; i < PARTNER_COUNT_WIN; i++) {
                for (j = 1; j <= PARTNER_MOVES; j++) {
                    c = (s8)winPartyDt[i].waza[j]->baseFpCost;
                    if (c != 0) {
                        fpCosts[validCount] = c;
                        slotP[validCount] = i;
                        slotW[validCount] = j;
                        validCount++;
                    }
                }
            }
            for (i = validCount - 1; i > 0; i--) {
                j = irand(i + 1);
                c = fpCosts[i];
                fpCosts[i] = fpCosts[j];
                fpCosts[j] = c;
            }
            for (i = 0; i < validCount; i++) {
                winPartyDt[slotP[i]].waza[slotW[i]]->baseFpCost = (u8)fpCosts[i];
            }
            break;
        case 2:
            for (i = 0; i < PARTNER_COUNT_WIN; i++) {
                for (j = 1; j <= PARTNER_MOVES; j++) {
                    wp = winPartyDt[i].waza[j];
                    if (wp->baseFpCost != 0) {
                        wp->baseFpCost = (u8)randBellCost();
                    }
                }
            }
            break;
        default:
            break;
    }
}

void ap_item_data_Apply(void) {
    APSettings* settings = ap_settings();
    unsigned long old;

    prices();
    if (settings->firstAttack) {
        itemDataTable[ITEM_FIRST_ATTACK].bp_cost = 0;
    }
    keyRenames();

    old = ap_randGetSeed();
    srand(settings->musicSeed);
    badgeBpCosts(settings->badgeBP);
    badgeFpCosts(settings->badgeFP);
    partnerFpCosts(settings->partnerFP);
    srand(old);
}
