// Авторы слива: @usup_dev and 
//@timemorantezz это переписанная
//версия с 16.116 на 16.118

#pragma once
#include "vendor/Dobby/include/dobby.h"

void hook_Gui(unsigned int pkt, int ll, const char* buffGUI);
extern void (*orig_Gui)(unsigned int pkt, int ll, const char* buffGUI);
void SetupHook();