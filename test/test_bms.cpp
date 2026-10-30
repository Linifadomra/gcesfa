/**
 * @file test_bms.cpp
 *
 * Test suite for the JAudio2 BMS sequence reader and JAS command table.
 */

#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

#include "esfa/interface/registry.hpp"
#include "gcesfa/formats/audio/bms.hpp"

int main()
{
    using namespace gcesfa::formats;

    esfa::interface::Registry registry;
    RegisterBms(registry);
    assert(registry.ContainsReader("bms"));
    assert(registry.ContainsWriter("bms"));

    assert(FindJasCommand(0x9F) == nullptr);
    assert(FindJasCommand(0xA0) != nullptr);

    const JasCommandInfo* tempo = FindJasCommand(0xE0);
    assert(tempo != nullptr);
    assert(tempo->argCount == 1);
    assert(tempo->argTypes == 0x0001);

    const JasCommandInfo* noteOn = FindJasCommand(0xB3);
    assert(noteOn != nullptr);
    assert(noteOn->argCount == 4);
    assert(noteOn->argTypes == 0x0040);

    const JasCommandInfo* last = FindJasCommand(0xFF);
    assert(last != nullptr);
    assert(last->argCount == 0);

    std::cout << "test_bms: ok\n";
    return 0;
}
