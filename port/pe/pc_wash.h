#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

void pc_wash_heard(uint64_t native, const uint64_t* cells, uint32_t count);  // a mod is about to call that native
void pc_wash_turn();

}
}
