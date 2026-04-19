struct Cheat
{
	bool fovcheat = false;
	float fovvalue = 90.0f;
	bool shotpowerboost = false;
	float shotpowervalue = 1.0f;
	bool noslow = false;
	bool infinitestamina = false;
	bool invincibility = false;
	bool airbreak = false;
	float airbreak_speed = 5.0f;
};
extern Cheat cheat;

#include <windows.h>
#include <iostream>
#include <TlHelp32.h>
#include <string>
#include <vector>
