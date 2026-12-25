/* What hits do to a vehicle. */
#include "pc/damage.h"

void pc_init_damage(PC_DAMAGE *d, PC_FLEET_KIND kind)
{
    const PC_DAMAGE intact = {kind, {0.0f}, 0.0f};

    *d = intact;
}
