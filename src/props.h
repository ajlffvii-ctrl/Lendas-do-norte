/* Lendas do Norte - casas e objetos da vila (tools/build_props.py, kit CC0 de Quaternius) */
#ifndef PROPS_H
#define PROPS_H

#include "trees.h"

enum { PM_HOUSE, PM_FENCE, PM_CRATE, PM_WELL, PM_TAVERN, PM_SHOP, PM_SMITH, PM_STALL, PM_FORGE,
       PM_TABLE, PM_BARREL, PM_COUNT };

/* [modelo * 2 + 0] = perto, [modelo * 2 + 1] = longe */
extern const TreeLod prop_lods[PM_COUNT * 2];
extern const float prop_chimney[PM_COUNT][3];   /* topo da chamine (y < 0 = sem) */

#endif
