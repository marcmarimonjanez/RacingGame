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

#define RACE_LAPS 3
#define BEST_TIMES_FILE "best_times.txt" // saved next to the .sln (working directory), kept between games

enum RaceState
{
	RACE_READY,    // the car waits behind the line: the clock starts when it crosses it
	RACE_RUNNING,
	RACE_FINISHED
};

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

	void DrawGears() const;
	void DrawHud() const;
	void DrawMinimap() const;
	void UpdateCamera(float dt, bool snap);

	// Race: laps, checkpoints and times
	void ResetRace();
	void UpdateRace(float dt); // called every physics step, after the car moved
	void LoadBestTimes();
	void SaveBestTimes() const;

	// void LetsCelebrate(); //I tried adding music for when you finish the race, but I ran out of time so I couldn't figure it out

	int EngineID;
	int OverchargeID;
	int HandbrakeID;

	bool Celebrate = false;

	float Engine_Start = 0.5f;
	float Engine_Max = 1.0f;
	float count = 0.1f;
	bool Frame = false;

	Timer Rev; //---This will allow us to make a better noise for the Midnight Motor
	Timer Burn;

private:
	Track track;

	Texture2D Track_LTN;
	Texture2D Cog;
	float gear_angle = 0.0f;

	Camera2D camera = { { SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT / 2.0f }, { 0.0f, 0.0f }, 0.0f, 1.0f };

	RaceState race_state = RACE_READY;
	int lap = 0; // 1 .. RACE_LAPS while running
	int next_checkpoint = 1; // index in TRACK_CHECKPOINTS
	int last_track_index = 0;
	float race_time = 0.0f; // seconds of simulation (PHYSICS_DT per step), so it does not depend on the FPS
	float lap_time = 0.0f;
	float last_lap = 0.0f;
	float lap_times[RACE_LAPS] = {};
	float best_lap = 0.0f; // 0 = no record yet
	float best_race = 0.0f;
	bool new_best_lap = false;
	bool new_best_race = false;
	float message_timer = 0.0f; // shows "LAP x" / "BEST LAP" for a moment

	std::vector<PhysicEntity*> entities; // owned (walls, barrels, car)
	std::vector<Barrel*> barrels; // shortcuts, not owned
	Car* car;
};
