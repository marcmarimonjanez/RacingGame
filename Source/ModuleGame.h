#pragma once

#include "Globals.h"
#include "Module.h"
#include "Track.h"
#include "Timer.h"

#include "raylib.h"
#include <vector>

class PhysicEntity;
class Barrel;
class Car;

class ModuleGame : public Module
{
public:
	ModuleGame(Application* app, bool start_enabled = true);
	~ModuleGame();

	bool Start();
	update_status Update();
	update_status PostUpdate();
	bool CleanUp();

	// Called by ModulePhysics before every step of the world
	void OnPhysicsStep() override;

	Texture2D MidnightMotor; //---The one and only!
	Texture2D Nitro; //---Experimental


private:
	void BuildWorld();
	void DestroyAllEntities();
	void ResetWorld();

	void UpdateTuning();
	void UpdatePlayerInput();

	void DrawTrack() const;

	int EngineID;
	int OverchargeID;
	int HandbrakeID;

	float Engine_Start = 0.5f;
	float Engine_Max = 1.0f;
	float count = 0.1f;
	bool Frame = false;

	Timer Rev; //---This will allow us to make a better noise for the Midnight Motor
	Timer Burn;

private:
	Track track;

	std::vector<PhysicEntity*> entities; // owned (walls, barrels, car)
	std::vector<Barrel*> barrels; // shortcuts, not owned
	Car* car;
};
