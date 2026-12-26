/* What each kind of boat is; the measures are in DESIGN.md, "Boats". */
#include <string.h>

#include "pc/boats.h"

const PC_BOAT_LOOK pc_boats[PC_BOAT_KINDS] = {
    [PC_BOAT_PIZZA] = {"boat_pizza", {NULL, NULL}, 1100.0f, 15.0f, 4.5f, 27.0f,
                       44.0f, 19.0f, {54.0f, 24.0f}, {84.0f, 68.0f},
                       {{-22.0f, 2.2f}, {-16.7f, 8.3f}, {0.0f, 9.0f},
                        {17.1f, 4.5f}}, 22.0f},
    [PC_BOAT_SPEED] = {"boat_speed", {"yellow", "navy"}, 900.0f, 19.0f, 6.0f,
                       27.0f, 44.0f, 17.0f, {54.0f, 24.0f}, {72.0f, 56.0f},
                       {{-22.0f, 2.0f}, {-16.2f, 7.7f}, {0.0f, 8.4f},
                        {18.0f, 3.4f}}, 22.0f},
    [PC_BOAT_LAUNCH] = {"boat_launch", {NULL, NULL}, 1000.0f, 12.0f, 3.5f,
                        27.0f, 44.0f, 16.0f, {54.0f, 24.0f}, {72.0f, 56.0f},
                        {{-21.6f, 2.5f}, {-20.7f, 4.0f}, {0.0f, 7.9f},
                         {18.0f, 3.2f}}, 22.0f},
    [PC_BOAT_FISHING] = {"boat_fishing", {"red", "green"}, 1800.0f, 6.0f, 2.0f,
                         27.0f, 43.0f, 19.0f, {54.0f, 24.0f}, {96.0f, 80.0f},
                         {{-20.7f, 7.6f}, {-10.8f, 9.0f}, {0.0f, 9.2f},
                          {17.1f, 5.4f}}, 22.0f},
    [PC_BOAT_SAIL] = {"boat_sail", {NULL, NULL}, 600.0f, 4.0f, 1.0f, 27.0f,
                      43.0f, 16.0f, {54.0f, 24.0f}, {124.0f, 108.0f},
                      {{-21.2f, 4.5f}, {-19.8f, 5.4f}, {-3.6f, 7.9f},
                       {16.2f, 3.2f}}, 21.8f},
    [PC_BOAT_PATROL] = {"boat_patrol", {NULL, NULL}, 2600.0f, 20.0f, 5.0f,
                        45.0f, 81.0f, 27.0f, {92.0f, 36.0f}, {132.0f, 80.0f},
                        {{-40.6f, 5.5f}, {-31.5f, 12.4f}, {0.0f, 13.2f},
                         {32.4f, 6.6f}}, 40.5f},
    [PC_BOAT_TRAWLER] = {"boat_trawler", {NULL, NULL}, 42000.0f, 5.0f, 0.8f,
                         72.0f, 136.0f, 41.0f, {148.0f, 66.0f},
                         {264.0f, 184.0f},
                         {{-68.4f, 16.9f}, {-45.0f, 19.8f}, {-9.0f, 20.2f},
                          {56.7f, 9.0f}}, 67.5f},
    [PC_BOAT_CUTTER] = {"boat_cutter", {NULL, NULL}, 38000.0f, 11.0f, 1.5f,
                        81.0f, 164.0f, 41.0f, {172.0f, 50.0f},
                        {252.0f, 144.0f},
                        {{-81.9f, 16.2f}, {-55.8f, 19.6f}, {-9.0f, 20.1f},
                         {65.7f, 8.4f}}, 81.5f},
    [PC_BOAT_CARGO] = {"ship_cargo", {NULL, NULL}, 900000.0f, 5.0f, 0.2f,
                       300.0f, 193.0f, 58.0f, {200.0f, 65.0f},
                       {288.0f, 152.0f},
                       {{-95.4f, 18.0f}, {-54.0f, 27.9f}, {45.0f, 27.9f},
                        {81.0f, 16.2f}}, 95.4f},
    [PC_BOAT_FERRY] = {"ship_ferry", {NULL, NULL}, 500000.0f, 5.0f, 0.2f,
                       300.0f, 150.0f, 57.0f, {160.0f, 60.0f},
                       {240.0f, 144.0f},
                       {{-73.8f, 19.8f}, {-54.0f, 27.0f}, {27.0f, 27.0f},
                        {62.1f, 16.2f}}, 73.8f}};

PC_BOAT_KIND pc_find_boat(const char *name)
{
    int kind = 0;

    while (kind < PC_BOAT_KINDS && strcmp(name, pc_boats[kind].name) != 0) {
        kind++;
    }
    return (PC_BOAT_KIND)kind;
}
