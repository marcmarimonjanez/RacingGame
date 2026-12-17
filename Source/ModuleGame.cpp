#include "Globals.h"
#include "Application.h"
#include "ModuleRender.h"
#include "ModuleGame.h"
#include "ModulePhysics.h"
#include "ModuleWindow.h"
#include "ModuleAudio.h"
#include "Entities.h"

#include <math.h>
#include <stdlib.h>

static float Clamp(float value, float min, float max) //<---Esta funcion fuerza valores a mantenerse en un rango específico, entre min y max
{
	return (value < min) ? min : (value > max) ? max : value;
}

ModuleGame::ModuleGame(Application* app, bool start_enabled) : Module(app, start_enabled)
{
	car = NULL;
}

ModuleGame::~ModuleGame()
{
}

bool ModuleGame::Start()
{
	LOG("Loading game");

	// The physics calls OnPhysicsStep before every step of the world
	App->physics->SetStepListener(this);

	App->audio->PlayMusic("Assets/Audio/Smashing-Windshields.wav"); //---Adding sick tunes, but on Module Game for Order 
	MidnightMotor = LoadTexture("Assets/Textures/Midnight-Motor.png");
	Nitro = LoadTexture("Assets/Textures/Nitro.png");
	EngineID = App->audio->LoadFx("Assets/Audio/Fx/Engine.wav");
	OverchargeID = App->audio->LoadFx("Assets/Audio/Fx/Overcharged.wav");
	HandbrakeID = App->audio->LoadFx("Assets/Audio/Fx/Handbrake.wav");

	Track_LTN = LoadTexture("Assets/Textures/LaterThatNight.png"); //----It looks a bit woobly, but I've got no time to draw it better
	Cog = LoadTexture("Assets/Textures/Cog.png");
	LoadBestTimes();
	


	BuildWorld();
	ResetWorld();

	return true;
}

bool ModuleGame::CleanUp()
{
	LOG("Unloading game");

	App->physics->SetStepListener(NULL);
	DestroyAllEntities();

	UnloadTexture(MidnightMotor);
	UnloadTexture(Nitro);
	UnloadTexture(Track_LTN);
	UnloadTexture(Cog);

	return true;
}

void ModuleGame::DestroyAllEntities()
{
	for (PhysicEntity* entity : entities)
	{
		App->physics->DestroyBody(entity->body);
		delete entity;
	}

	entities.clear();
	barrels.clear();
	car = NULL;
}

// World ----------------------------------------------------------------------------------------

void ModuleGame::BuildWorld()
{
	ModulePhysics* physics = App->physics;

	// Walls. The outer one goes counter-clockwise and the inner one clockwise ON SCREEN (see TrackData.h)
	entities.push_back(new Wall(physics, TRACK_OUTER_WALL, TRACK_OUTER_POINTS * 2));
	entities.push_back(new Wall(physics, TRACK_INNER_WALL, TRACK_INNER_POINTS * 2));

	// Loose barrels of different size and weight
	for (int i = 0; i < TRACK_BARREL_COUNT; ++i)
	{
		int radius = 10 + (i % 3) * 2;
		float density = 2.0f + (i % 4);
		Barrel* barrel = new Barrel(physics, TRACK_BARRELS[i * 2], TRACK_BARRELS[i * 2 + 1], radius, density);
		barrels.push_back(barrel);
		entities.push_back(barrel);
	}

	car = new Car(physics, this);
	entities.push_back(car);
}

// Puts the car behind the start line and every barrel in its place
void ModuleGame::ResetWorld()
{
	car->Reset(track, track.GetPointCount() - 8, 0.0f);

	for (Barrel* barrel : barrels)
		barrel->Reset();

	ResetRace();
	UpdateCamera(0.0f, true);
}

// The world is bigger than the window: the camera follows the car, looking a bit ahead of it, and stops at the
// borders of the world
void ModuleGame::UpdateCamera(float dt, bool snap)
{
	Vector2 p = car->GetPosition();
	b2Vec2 v = car->body->body->GetLinearVelocity();
	Vector2 desired = { p.x + v.x * PIXELS_PER_METER * 0.35f, p.y + v.y * PIXELS_PER_METER * 0.35f };

	if (snap)
		camera.target = desired;
	else
	{
		float k = Clamp(5.0f * dt, 0.0f, 1.0f);
		camera.target.x += (desired.x - camera.target.x) * k;
		camera.target.y += (desired.y - camera.target.y) * k;
	}

	camera.target.x = Clamp(camera.target.x, SCREEN_WIDTH / 2.0f, TRACK_WORLD_W - SCREEN_WIDTH / 2.0f);
	camera.target.y = Clamp(camera.target.y, SCREEN_HEIGHT / 2.0f, TRACK_WORLD_H - SCREEN_HEIGHT / 2.0f);

	App->renderer->world_camera = camera;
}

// Physics: forces are applied before EVERY step ------------------------------------------------

void ModuleGame::OnPhysicsStep()
{
	car->ApplyForces(App->physics, track);

	for (Barrel* barrel : barrels)
		barrel->ApplyForces(App->physics, track);

	UpdateRace(PHYSICS_DT);
}

// Race: laps, checkpoints, times ---------------------------------------------------------------

void ModuleGame::ResetRace()
{
	race_state = RACE_READY;
	lap = 0;
	next_checkpoint = 1;
	last_track_index = car->track_index;
	race_time = 0.0f;
	lap_time = 0.0f;
	last_lap = 0.0f;
	for (int i = 0; i < RACE_LAPS; ++i)
		lap_times[i] = 0.0f;
	new_best_lap = false;
	new_best_race = false;
	message_timer = 0.0f;
}

// The car follows the centerline (track_index). Crossing the line forwards = the index jumps from the end of the
// loop to the beginning. A lap only counts if the car went through every checkpoint in order (no shortcuts, no
// going back and forth over the line).
void ModuleGame::UpdateRace(float dt)
{
	int n = track.GetPointCount();
	int current = car->track_index;
	bool crossed_forward = (last_track_index > n * 3 / 4) && (current < n / 4);
	last_track_index = current;

	if (race_state == RACE_READY)
	{
		if (crossed_forward)
		{
			race_state = RACE_RUNNING;
			lap = 1;
			next_checkpoint = 1;
			race_time = 0.0f;
			lap_time = 0.0f;
		}
		return;
	}

	if (race_state != RACE_RUNNING)
		return;

	race_time += dt;
	lap_time += dt;

	if (next_checkpoint < TRACK_CHECKPOINT_COUNT)
	{
		int checkpoint = TRACK_CHECKPOINTS[next_checkpoint];
		if (current >= checkpoint && current < checkpoint + 20)
			++next_checkpoint;
	}

	if (crossed_forward && next_checkpoint == TRACK_CHECKPOINT_COUNT)
	{
		// Lap done
		last_lap = lap_time;
		lap_times[lap - 1] = lap_time;
		new_best_lap = (best_lap <= 0.0f || lap_time < best_lap);
		if (new_best_lap)
			best_lap = lap_time;

		if (lap >= RACE_LAPS)
		{
			race_state = RACE_FINISHED;
			new_best_race = (best_race <= 0.0f || race_time < best_race);
			if (new_best_race)
				best_race = race_time;
		}
		else
		{
			++lap;
			lap_time = 0.0f;
			next_checkpoint = 1;
		}

		if (new_best_lap || new_best_race)
			SaveBestTimes();

		message_timer = 2.0f;
	}
}

// best_times.txt: "best_lap best_race" in seconds (0 = no record)
void ModuleGame::LoadBestTimes()
{
	best_lap = 0.0f;
	best_race = 0.0f;

	if (!FileExists(BEST_TIMES_FILE))
		return;

	char* text = LoadFileText(BEST_TIMES_FILE);
	if (text == NULL)
		return;

	char* end = NULL;
	best_lap = (float)strtod(text, &end);
	best_race = (float)strtod(end, NULL);
	if (best_lap < 0.0f) best_lap = 0.0f;
	if (best_race < 0.0f) best_race = 0.0f;
	UnloadFileText(text);

	LOG("Best times loaded: lap %.3f s, race %.3f s", best_lap, best_race);
}

void ModuleGame::SaveBestTimes() const
{
	char text[64];
	snprintf(text, sizeof(text), "%.3f %.3f\n", best_lap, best_race);
	if (!SaveFileText(BEST_TIMES_FILE, text))
		LOG("Could not save %s", BEST_TIMES_FILE);
}

// Update ---------------------------------------------------------------------------------------

update_status ModuleGame::Update()
{
	UpdateTuning();
	UpdatePlayerInput();
	

	if (IsKeyPressed(KEY_R) || (race_state == RACE_FINISHED && IsKeyPressed(KEY_ENTER)) )
	{
		ResetWorld();
	}
		

	float dt = GetFrameTime();
	UpdateCamera(dt, false);
	gear_angle += 40.0f * dt; // degrees per second
	if (message_timer > 0.0f) {
		message_timer -= dt;
	}
		

	return UPDATE_CONTINUE;
}

void ModuleGame::UpdateTuning()
{
	Surface& asphalt = track.GetSurface(SURF_ASPHALT);

	// Friction of the asphalt (Lesson 5): static (grip) and dynamic (sliding)
	if (IsKeyPressed(KEY_Z) || IsKeyPressedRepeat(KEY_Z)) asphalt.static_friction = Clamp(asphalt.static_friction - 0.05f, 0.05f, 2.0f);
	if (IsKeyPressed(KEY_X) || IsKeyPressedRepeat(KEY_X)) asphalt.static_friction = Clamp(asphalt.static_friction + 0.05f, 0.05f, 2.0f);
	if (IsKeyPressed(KEY_C) || IsKeyPressedRepeat(KEY_C)) asphalt.dynamic_friction = Clamp(asphalt.dynamic_friction - 0.05f, 0.05f, 2.0f);
	if (IsKeyPressed(KEY_V) || IsKeyPressedRepeat(KEY_V)) asphalt.dynamic_friction = Clamp(asphalt.dynamic_friction + 0.05f, 0.05f, 2.0f);

	// Target FPS
	if (IsKeyPressed(KEY_F4)) App->window->SetTargetFps(App->window->GetTargetFps() - 15);
	if (IsKeyPressed(KEY_F5)) App->window->SetTargetFps(App->window->GetTargetFps() + 15);
}

void ModuleGame::UpdatePlayerInput()
{
	CarInput input;
	input.throttle = (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) ? 1.0f : 0.0f;
	input.brake = (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) ? 1.0f : 0.0f;
	input.steer = 0.0f;
	if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) input.steer += 1.0f;
	if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) input.steer -= 1.0f;
	input.handbrake = IsKeyDown(KEY_SPACE);

	input.Nitro = IsKeyDown(KEY_LEFT_SHIFT);

	car->input = input;

	//---These lines make the car rev up the engine [Sound-wise], I think it turned out pretty sweet :]
	if (input.throttle && !input.brake && !input.Nitro)
	{
		if(Engine_Start+count <= Engine_Max)
		{
			if (Rev.ReadSec() >= 0.3)
			{
				count += 0.1f;
				Rev.Start();
			}
		}
		App->audio->PlayLoopFx(EngineID, 1.0f, Engine_Start + count); //ID, Volume, Pitch -- [The pitch might be useful for better car noises...]
	}
	else
	{
		count = 0.1f;
	}
	if (input.brake)
	{
		App->audio->PlayLoopFx(EngineID, 1.0f, Engine_Start);
	}
	if (input.Nitro)
	{
		App->audio->PlayLoopFx(OverchargeID, 1.0f, 1.0f);
	}
	if (input.handbrake)
	{
		App->audio->PlayLoopFx(HandbrakeID, 1.0f, 2.0f);
	}
}

//Drawing Parts
update_status ModuleGame::PostUpdate()
{
	BeginMode2D(camera); // everything in world coordinates until EndMode2D

	DrawTexture(Track_LTN, 0, 0, WHITE); //---- Our track gets Drawn :]
	DrawGears();

	for (const Barrel* barrel : barrels)
		barrel->Draw();

	//---Rendering the main car [Midnight Motor]
	Vector2 Player_Position = car->GetPosition();
	float angle_car = car->GetAngle();
	Rectangle source_car = { 0.0f, 0.0f, 56.0f, 29.0f };

	Rectangle Player_Body = { Player_Position.x, Player_Position.y, (float)(CAR_HALF_LENGTH * 2), (float)(CAR_HALF_WIDTH * 2) };
	//-----[28 y 14 son las mesuras divididas entre 2 de Source, es para centrar los pivotes / Source es el tamaño del Sprite] :)
	App->renderer->Draw(MidnightMotor, Player_Position.x, Player_Position.y, NULL, source_car, angle_car * RAD2DEG, 28, 14);

	if (IsKeyDown(KEY_LEFT_SHIFT))
	{
		Rectangle source_nitro1 = { 0.0f, 0.0f, 18.0f, 9.0f };
		Rectangle source_nitro2 = { 18.0f, 0.0f, 18.0f, 9.0f };

		float offset_x = -40.0f;

		float cos = cosf(angle_car); //<--- [Funciones que obtienen los cosinos y sinus, vienen con la dependéncia de corecrt_math]
		float sin = sinf(angle_car);

		//-----[Estas formulas calculan la dirección despues de la rotación, así el Nitro estará colocado justo detrás del coche en cada angulo]
		float nitro_x = Player_Position.x + (offset_x * cos - 0 * sin);
		float nitro_y = Player_Position.y + (offset_x * sin + 0.1 * cos);
		if (Burn.ReadSec() >= 0.3)
		{
			Frame = !Frame;
			Burn.Start();
		}

		switch (Frame)
		{
		case true:
			App->renderer->Draw(Nitro, nitro_x, nitro_y, NULL, source_nitro1, angle_car * RAD2DEG, 9, 4.5f);
			break;
		case false:
			App->renderer->Draw(Nitro, nitro_x, nitro_y, NULL, source_nitro2, angle_car * RAD2DEG, 9, 4.5f);
			break;
		}
	}


	/*car->Draw();*/

	// Debug shapes on top of everything (F1)
	App->physics->DrawDebug();

	EndMode2D(); // screen coordinates: HUD and minimap
	DrawMinimap();
	DrawHud();

	return UPDATE_CONTINUE;
}

void ModuleGame::DrawGears() const
{
	Rectangle source = { 0.0f, 0.0f, (float)Cog.width, (float)Cog.height };
	for (int i = 0; i < TRACK_GEAR_COUNT; ++i)
	{
		float x = (float)TRACK_GEARS[i * 4];
		float y = (float)TRACK_GEARS[i * 4 + 1];
		float r = (float)TRACK_GEARS[i * 4 + 2];
		float dir = (float)TRACK_GEARS[i * 4 + 3];
		// Small gears spin faster, like real meshing gears
		float angle = gear_angle * dir * (60.0f / r);
		DrawTexturePro(Cog, source, Rectangle{ x, y, r * 2.0f, r * 2.0f }, Vector2{ r, r }, angle, WHITE);
	}
}

// HUD ------------------------------------------------------------------------------------------

static const Color HUD_BRASS = { 214, 168, 88, 255 };
static const Color HUD_IVORY = { 240, 228, 200, 255 };
static const Color HUD_GREEN = { 120, 220, 150, 255 };
static const Color HUD_DIM = { 140, 120, 96, 255 };

static const char* FormatTime(float seconds)
{
	if (seconds <= 0.0f)
		return "-:--.---";

	int ms = (int)(seconds * 1000.0f + 0.5f);
	return TextFormat("%d:%02d.%03d", ms / 60000, (ms / 1000) % 60, ms % 1000);
}

static void DrawCentered(const char* text, int cx, int y, int size, Color color)
{
	DrawText(text, cx - MeasureText(text, size) / 2, y, size, color);
}

void ModuleGame::DrawHud() const
{
	// Brass panel in the top left corner of the screen
	const int hud_x = 12, hud_y = 12, hud_w = 170, hud_h = 268;
	DrawRectangleRounded(Rectangle{ (float)hud_x, (float)hud_y, (float)hud_w, (float)hud_h }, 0.08f, 6, Color{ 122, 86, 38, 255 });
	DrawRectangleRounded(Rectangle{ hud_x + 4.0f, hud_y + 4.0f, hud_w - 8.0f, hud_h - 8.0f }, 0.07f, 6, Color{ 196, 150, 72, 255 });
	DrawRectangleRounded(Rectangle{ hud_x + 9.0f, hud_y + 9.0f, hud_w - 18.0f, hud_h - 18.0f }, 0.06f, 6, Color{ 26, 22, 20, 235 });

	int cx = hud_x + hud_w / 2;
	int y = hud_y + 16;
	const int row = 38;

	DrawCentered("Later That Night", cx, y, 10, HUD_BRASS);
	y += 16;

	DrawCentered("LAP", cx, y, 10, HUD_DIM);
	DrawCentered(TextFormat("%d / %d", (lap > 0) ? lap : 0, RACE_LAPS), cx, y + 11, 20, HUD_IVORY);
	y += row;

	DrawCentered("RACE", cx, y, 10, HUD_DIM);
	if (race_state == RACE_READY)
	{
		bool blink = fmodf((float)GetTime(), 1.0f) < 0.6f;
		DrawCentered("CROSS THE", cx, y + 9, 10, blink ? HUD_BRASS : HUD_DIM);
		DrawCentered("START LINE", cx, y + 21, 10, blink ? HUD_BRASS : HUD_DIM);
	}
	else
		DrawCentered(FormatTime(race_time), cx, y + 11, 20, HUD_IVORY);
	y += row;

	DrawCentered("THIS LAP", cx, y, 10, HUD_DIM);
	DrawCentered(FormatTime(race_state == RACE_RUNNING ? lap_time : 0.0f), cx, y + 11, 20, HUD_IVORY);
	y += row;

	DrawCentered("LAST LAP", cx, y, 10, HUD_DIM);
	DrawCentered(FormatTime(last_lap), cx, y + 11, 20, HUD_IVORY);
	y += row;

	DrawCentered("BEST LAP", cx, y, 10, HUD_DIM);
	DrawCentered(FormatTime(best_lap), cx, y + 11, 20, new_best_lap ? HUD_GREEN : HUD_BRASS);
	y += row;

	DrawCentered(TextFormat("BEST RACE (%d LAPS)", RACE_LAPS), cx, y, 10, HUD_DIM);
	DrawCentered(FormatTime(best_race), cx, y + 11, 20, new_best_race ? HUD_GREEN : HUD_BRASS);

	// Short message in the middle of the circuit after every lap
	if (race_state == RACE_RUNNING && message_timer > 0.0f)
	{
		const char* text = new_best_lap ? TextFormat("LAP %d / %d  -  BEST LAP!", lap, RACE_LAPS) : TextFormat("LAP %d / %d", lap, RACE_LAPS);
		int w = MeasureText(text, 30);
		DrawRectangle(SCREEN_WIDTH / 2 - w / 2 - 14, 24, w + 28, 44, Color{ 20, 16, 14, 210 });
		DrawText(text, SCREEN_WIDTH / 2 - w / 2, 31, 30, new_best_lap ? HUD_GREEN : HUD_IVORY);
	}

	// Results
	if (race_state == RACE_FINISHED)
	{
		DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Color{ 0, 0, 0, 150 });

		int w = 380, h = 170 + RACE_LAPS * 22;
		int x = SCREEN_WIDTH / 2 - w / 2, top = SCREEN_HEIGHT / 2 - h / 2;
		DrawRectangle(x - 6, top - 6, w + 12, h + 12, Color{ 122, 86, 38, 255 });
		DrawRectangle(x, top, w, h, Color{ 26, 22, 20, 245 });
		DrawRectangleLines(x + 4, top + 4, w - 8, h - 8, HUD_BRASS);

		int mid = SCREEN_WIDTH / 2;
		int ty = top + 18;
		DrawCentered("FINISH!", mid, ty, 40, HUD_BRASS);
		ty += 50;
		DrawCentered(FormatTime(race_time), mid, ty, 30, HUD_IVORY);
		ty += 36;
		if (new_best_race)
			DrawCentered("NEW RECORD!", mid, ty, 20, HUD_GREEN);
		else
			DrawCentered(TextFormat("Record: %s", FormatTime(best_race)), mid, ty, 20, HUD_DIM);
		ty += 30;

		for (int i = 0; i < RACE_LAPS; ++i)
		{
			bool best = (lap_times[i] > 0.0f && fabsf(lap_times[i] - best_lap) < 0.0005f);
			DrawCentered(TextFormat("Lap %d   %s", i + 1, FormatTime(lap_times[i])), mid, ty, 20, best ? HUD_GREEN : HUD_IVORY);
			ty += 22;
		}

		ty += 8;
		DrawCentered("ENTER or R: race again", mid, ty, 10, HUD_BRASS);
	}
}

// Minimap: the whole circuit in the bottom right corner, with the car and the start line
void ModuleGame::DrawMinimap() const
{
	const float size = 170.0f;
	float scale = size / (float)((TRACK_WORLD_W > TRACK_WORLD_H) ? TRACK_WORLD_W : TRACK_WORLD_H);
	float w = TRACK_WORLD_W * scale, h = TRACK_WORLD_H * scale;
	float x0 = SCREEN_WIDTH - w - 16.0f, y0 = SCREEN_HEIGHT - h - 16.0f;

	DrawRectangleRounded(Rectangle{ x0 - 6.0f, y0 - 6.0f, w + 12.0f, h + 12.0f }, 0.08f, 6, Color{ 122, 86, 38, 255 });
	DrawRectangleRounded(Rectangle{ x0 - 2.0f, y0 - 2.0f, w + 4.0f, h + 4.0f }, 0.08f, 6, Color{ 26, 22, 20, 230 });

	int n = track.GetPointCount();
	for (int i = 0; i < n; ++i)
	{
		Vector2 a = track.GetPoint(i), b = track.GetPoint(i + 1);
		DrawLineEx(Vector2{ x0 + a.x * scale, y0 + a.y * scale }, Vector2{ x0 + b.x * scale, y0 + b.y * scale }, 4.0f, Color{ 196, 150, 72, 255 });
	}

	Vector2 s = track.GetPoint(0), l = track.GetNormalLeft(0);
	float half = TRACK_ROAD_HALF_WIDTH * scale + 3.0f;
	DrawLineEx(Vector2{ x0 + s.x * scale + l.x * half, y0 + s.y * scale + l.y * half },
			   Vector2{ x0 + s.x * scale - l.x * half, y0 + s.y * scale - l.y * half }, 2.0f, HUD_IVORY);

	Vector2 p = car->GetPosition();
	DrawCircleV(Vector2{ x0 + p.x * scale, y0 + p.y * scale }, 4.0f, Color{ 230, 60, 50, 255 });
}
