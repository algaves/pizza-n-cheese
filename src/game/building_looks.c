/* The table of the buildings that a level can name. */
#include "pc/building.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "building_blocks.h"

#define LIST(array) array, (int)(sizeof(array) / sizeof((array)[0]))

static const PC_BUILDING_FORM pizzeria = {
    16.0f, 5.0f, 48.0f, 60.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 112.0f, 26.0f, 18.0f},
     {PC_SIDE_EAST, 0.0f, 60.0f, 26.0f, 18.0f}}, 2, NULL, 0};
static const PC_BUILDING_FORM house = {
    9.0f, 6.0f, 25.0f, 30.0f, 27.0f, 12.0f,
    {{PC_SIDE_SOUTH, 0.0f, 24.0f, 25.0f, 21.0f}}, 1, NULL, 0};
static const PC_BUILDING_FORM bakery = {
    12.0f, 4.0f, 22.0f, 33.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 66.0f, 24.0f, 16.0f}}, 1, LIST(bakery_type)};
static const PC_BUILDING_FORM office = {
    30.0f, 4.0f, 101.0f, 114.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 44.0f, 26.0f, 22.0f}}, 1, LIST(office_type)};
static const PC_BUILDING_FORM warehouse = {
    9.0f, 4.0f, 49.0f, 59.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 118.0f, 43.0f, 34.0f}}, 1, LIST(warehouse_type)};
static const PC_BUILDING_FORM clock_form = {
    16.0f, 5.0f, 101.0f, 114.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 36.0f, 29.0f, 25.0f}}, 1, NULL, 0};
static const PC_BUILDING_FORM market = {
    14.0f, 5.0f, 48.0f, 60.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 154.0f, 28.0f, 20.0f},
     {PC_SIDE_EAST, 0.0f, 120.0f, 28.0f, 20.0f},
     {PC_SIDE_NORTH, 0.0f, 154.0f, 28.0f, 20.0f},
     {PC_SIDE_WEST, 0.0f, 120.0f, 28.0f, 20.0f}}, 4, NULL, 0};
static const PC_BUILDING_FORM flats = {
    8.0f, 4.0f, 49.0f, 60.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, -37.5f, 21.0f, 26.0f, 22.0f},
     {PC_SIDE_SOUTH, 37.5f, 21.0f, 26.0f, 22.0f}}, 2, LIST(flats_type)};
static const PC_BUILDING_FORM plain = {
    8.0f, 5.0f, 75.0f, 87.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, -12.0f, 24.0f, 26.0f, 21.0f}}, 1, LIST(plain_type)};

static const PC_BUILDING_FORM apartments = {
    14.0f, 4.0f, 76.0f, 87.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 30.0f, 27.0f, 22.0f}}, 1, LIST(apartments_type)};
static const PC_BUILDING_FORM terrace = {
    5.0f, 5.0f, 50.0f, 56.0f, 24.0f, 58.0f,
    {{PC_SIDE_SOUTH, -87.0f, 20.0f, 26.5f, 22.5f},
     {PC_SIDE_SOUTH, -37.0f, 20.0f, 26.5f, 22.5f},
     {PC_SIDE_SOUTH, 13.0f, 20.0f, 26.5f, 22.5f},
     {PC_SIDE_SOUTH, 63.0f, 20.0f, 26.5f, 22.5f}}, 4, LIST(terrace_type)};
static const PC_BUILDING_FORM dock = {
    6.0f, 4.0f, 49.0f, 58.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 134.0f, 41.0f, 34.0f}}, 1, LIST(dock_type)};
static const PC_BUILDING_FORM hotel = {
    18.0f, 4.0f, 101.0f, 114.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 56.0f, 30.0f, 25.0f}}, 1, LIST(hotel_type)};
static const PC_BUILDING_FORM containers = {
    1.0f, 0.0f, 47.0f, 50.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 0.0f, 0.0f, 0.0f}}, 0, LIST(containers_type)};
static const PC_BUILDING_FORM windmill = {
    28.0f, 8.0f, 83.0f, 91.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 24.0f, 26.0f, 22.0f}}, 1, NULL, 0};
static const PC_BUILDING_FORM lighthouse = {
    22.0f, 7.0f, 90.0f, 97.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 22.0f, 26.0f, 22.0f}}, 1, NULL, 0};
static const PC_BUILDING_FORM hangar = {
    8.0f, 4.0f, 46.0f, 55.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 0.0f, 0.0f, 0.0f}}, 0, NULL, 0};
static const PC_BUILDING_FORM terminal = {
    14.0f, 5.0f, 48.0f, 59.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 168.0f, 29.0f, 22.0f}}, 1, NULL, 0};
static const PC_BUILDING_FORM clubhouse = {
    14.0f, 5.0f, 49.0f, 60.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 134.0f, 28.0f, 20.0f}}, 1, NULL, 0};
static const PC_BUILDING_FORM dancehall = {
    20.0f, 5.0f, 50.0f, 61.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 64.0f, 30.0f, 23.0f}}, 1, NULL, 0};
static const PC_BUILDING_FORM arena = {
    140.0f, 6.0f, 72.0f, 80.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 72.0f, 40.0f, 33.0f}}, 1, NULL, 0};
static const PC_BUILDING_FORM tower = {
    30.0f, 8.0f, 90.0f, 98.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 26.0f, 27.0f, 22.0f}}, 1, NULL, 0};
static const PC_BUILDING_FORM barn = {
    5.0f, 6.0f, 44.0f, 50.0f, 26.0f, 50.0f,
    {{PC_SIDE_SOUTH, 0.0f, 54.0f, 42.0f, 37.0f}}, 1, NULL, 0};
static const PC_BUILDING_FORM greenhouse = {
    5.0f, 4.0f, 25.0f, 29.0f, 18.0f, 34.0f,
    {{PC_SIDE_SOUTH, 0.0f, 24.0f, 26.0f, 22.0f}}, 1, NULL, 0};
static const PC_BUILDING_FORM villa = {
    12.0f, 5.0f, 23.0f, 33.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 40.0f, 26.0f, 19.0f}}, 1, NULL, 0};
static const PC_BUILDING_FORM garage = {
    10.0f, 5.0f, 49.0f, 60.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 124.0f, 43.0f, 36.0f}}, 1, NULL, 0};
static const PC_BUILDING_FORM gas_station = {
    12.0f, 4.0f, 23.0f, 34.0f, 0.0f, 0.0f,
    {{PC_SIDE_SOUTH, 0.0f, 74.0f, 25.0f, 17.0f}}, 1, NULL, 0};

/* Those that stand in for others, by their place in the table. */
enum {
    PIZZERIA,
    HOUSE,
    HOUSE_TEAL,
    HOUSE_OCHRE,
    BAKERY,
    BAKERY_CAFE,
    BAKERY_SWEETS,
    BAKERY_FLOWERS,
    BAKERY_TOOLS,
    OFFICE,
    OFFICE_BURGUNDY,
    OFFICE_NAVY,
    WAREHOUSE,
    WAREHOUSE_GREEN,
    WAREHOUSE_BURGUNDY,
    CLOCK,
    MARKET,
    FLATS,
    FLATS_GREEN,
    PLAIN,
    PLAIN_BUTTER,
    PLAIN_DUSK
};

/*
 * cmake/web-assets.cmake reads this table too: a row's first line has the name,
 * its stand-in and, if it has no form, NULL.
 */
const PC_BUILDING_LOOK pc_building_looks[PC_BUILDING_LOOKS] = {
    {"pizzeria", 140.0f, 120.0f, 2, PIZZERIA,
     &pizzeria, LIST(pizzeria_blocks)},
    {"house", 100.0f, 90.0f, 1, HOUSE,
     &house, LIST(house_blocks)},
    {"house_teal", 100.0f, 90.0f, 1, HOUSE_TEAL,
     &house, LIST(house_teal_blocks)},
    {"house_ochre", 100.0f, 90.0f, 1, HOUSE_OCHRE,
     &house, LIST(house_ochre_blocks)},
    {"bakery", 84.0f, 60.0f, 1, BAKERY,
     &bakery, LIST(bakery_blocks)},
    {"bakery_cafe", 84.0f, 60.0f, 1, BAKERY_CAFE,
     &bakery, LIST(bakery_cafe_blocks)},
    {"bakery_sweets", 84.0f, 60.0f, 1, BAKERY_SWEETS,
     &bakery, LIST(bakery_sweets_blocks)},
    {"bakery_flowers", 84.0f, 60.0f, 1, BAKERY_FLOWERS,
     &bakery, LIST(bakery_flowers_blocks)},
    {"bakery_tools", 84.0f, 60.0f, 1, BAKERY_TOOLS,
     &bakery, LIST(bakery_tools_blocks)},
    {"office", 120.0f, 120.0f, 4, OFFICE,
     &office, LIST(office_blocks)},
    {"office_burgundy", 120.0f, 120.0f, 4, OFFICE_BURGUNDY,
     &office, LIST(office_burgundy_blocks)},
    {"office_navy", 120.0f, 120.0f, 4, OFFICE_NAVY,
     &office, LIST(office_navy_blocks)},
    {"warehouse", 130.0f, 150.0f, 2, WAREHOUSE,
     &warehouse, LIST(warehouse_blocks)},
    {"warehouse_green", 130.0f, 150.0f, 2, WAREHOUSE_GREEN,
     &warehouse, LIST(warehouse_green_blocks)},
    {"warehouse_burgundy", 130.0f, 150.0f, 2, WAREHOUSE_BURGUNDY,
     &warehouse, LIST(warehouse_burgundy_blocks)},
    {"clock", 120.0f, 110.0f, 4, CLOCK,
     &clock_form, LIST(clock_blocks)},
    {"market", 180.0f, 150.0f, 2, MARKET,
     &market, LIST(market_blocks)},
    {"flats", 120.0f, 60.0f, 2, FLATS,
     &flats, LIST(flats_blocks)},
    {"flats_green", 120.0f, 60.0f, 2, FLATS_GREEN,
     &flats, LIST(flats_green_blocks)},
    {"plain", 120.0f, 100.0f, 3, PLAIN,
     &plain, LIST(plain_blocks)},
    {"plain_butter", 120.0f, 100.0f, 3, PLAIN_BUTTER,
     &plain, LIST(plain_butter_blocks)},
    {"plain_dusk", 120.0f, 100.0f, 3, PLAIN_DUSK,
     &plain, LIST(plain_dusk_blocks)},
    /*
     * A name without a whole set of pictures stretches the one of nearest size
     * and use instead: for these that is another's.
     */
    {"apartments", 110.0f, 110.0f, 3, PLAIN,
     &apartments, LIST(apartments_blocks)},
    {"apartments_mint", 110.0f, 110.0f, 3, PLAIN_DUSK,
     &apartments, LIST(apartments_mint_blocks)},
    {"apartments_blue", 110.0f, 110.0f, 3, PLAIN_BUTTER,
     &apartments, LIST(apartments_blue_blocks)},
    {"terrace", 200.0f, 84.0f, 2, FLATS,
     &terrace, NULL, 0},
    {"terrace_slate", 200.0f, 84.0f, 2, FLATS_GREEN,
     &terrace, NULL, 0},
    {"terrace_ochre", 200.0f, 84.0f, 2, FLATS,
     &terrace, NULL, 0},
    {"dock", 150.0f, 90.0f, 2, WAREHOUSE,
     &dock, LIST(dock_blocks)},
    {"dock_navy", 150.0f, 90.0f, 2, WAREHOUSE_GREEN,
     &dock, LIST(dock_navy_blocks)},
    {"hotel", 160.0f, 120.0f, 4, OFFICE,
     &hotel, LIST(hotel_blocks)},
    {"hotel_rose", 160.0f, 120.0f, 4, OFFICE_BURGUNDY,
     &hotel, LIST(hotel_rose_blocks)},
    {"hotel_green", 160.0f, 120.0f, 4, OFFICE_NAVY,
     &hotel, LIST(hotel_green_blocks)},
    {"containers", 90.0f, 40.0f, 2, FLATS,
     &containers, NULL, 0},
    {"containers_red", 90.0f, 40.0f, 2, FLATS,
     &containers, NULL, 0},
    {"containers_green", 90.0f, 40.0f, 2, FLATS_GREEN,
     &containers, NULL, 0},
    {"bakery_gelato", 84.0f, 60.0f, 1, BAKERY_SWEETS,
     &bakery, LIST(bakery_gelato_blocks)},
    {"bakery_ices", 84.0f, 60.0f, 1, BAKERY_CAFE,
     &bakery, LIST(bakery_ices_blocks)},
    {"windmill", 56.0f, 56.0f, 4, CLOCK,
     &windmill, LIST(windmill_blocks)},
    {"lighthouse", 44.0f, 44.0f, 4, CLOCK,
     &lighthouse, LIST(lighthouse_blocks)},
    {"hangar", 200.0f, 150.0f, 2, WAREHOUSE,
     &hangar, LIST(hangar_blocks)},
    {"terminal", 300.0f, 110.0f, 2, MARKET,
     &terminal, LIST(terminal_blocks)},
    {"clubhouse", 160.0f, 100.0f, 2, MARKET,
     &clubhouse, LIST(clubhouse_blocks)},
    {"dancehall", 150.0f, 110.0f, 2, MARKET,
     &dancehall, LIST(dancehall_blocks)},
    {"arena", 340.0f, 280.0f, 4, MARKET,
     &arena, LIST(arena_blocks)},
    {"tower", 60.0f, 60.0f, 4, OFFICE,
     &tower, LIST(tower_blocks)},
    {"barn", 130.0f, 90.0f, 2, HOUSE,
     &barn, LIST(barn_blocks)},
    {"greenhouse", 110.0f, 60.0f, 1, BAKERY,
     &greenhouse, LIST(greenhouse_blocks)},
    {"villa", 130.0f, 100.0f, 1, HOUSE,
     &villa, LIST(villa_blocks)},
    {"garage", 140.0f, 110.0f, 2, WAREHOUSE,
     &garage, LIST(garage_blocks)},
    {"gas_station", 100.0f, 70.0f, 1, BAKERY,
     &gas_station, LIST(gas_station_blocks)},
};

const PC_BUILDING_LOOK *pc_find_building_look(const char *name)
{
    int i;

    for (i = 0; i < PC_BUILDING_LOOKS; i++) {
        if (strcmp(pc_building_looks[i].name, name) == 0) {
            return &pc_building_looks[i];
        }
    }
    return NULL;
}

int pc_choose_building_turn(float angle, const bool there[4])
{
    float least = INFINITY;
    int i, best = -1;

    for (i = 0; i < 4; i++) {
        const float left = remainderf(angle - 90.0f * i, 360.0f);

        /* Halfway between two it is the one further clockwise. */
        if (there[i] && (fabsf(left) < least ||
                         (fabsf(left) == least && left < 0.0f))) {
            least = fabsf(left);
            best = i;
        }
    }
    return best;
}

const PC_BUILDING_BLOCK *pc_get_building_block(const PC_BUILDING_LOOK *look,
                                               int index)
{
    const int common = look->form->block_count;

    return index < common ? &look->form->blocks[index]
                          : &look->blocks[index - common];
}
