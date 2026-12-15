#include "Globals.h"
#include "Application.h"
#include "ModuleRender.h"
#include "ModuleGame.h"
#include "ModulePhysics.h"
#include "ModuleWindow.h"
#include "ModuleAudio.h"
#include "Entities.h"

#include <math.h>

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
}

// Physics: forces are applied before EVERY step ------------------------------------------------

void ModuleGame::OnPhysicsStep()
{
	car->ApplyForces(App->physics, track);

	for (Barrel* barrel : barrels)
		barrel->ApplyForces(App->physics, track);
}

// Update ---------------------------------------------------------------------------------------

update_status ModuleGame::Update()
{
	UpdateTuning();
	UpdatePlayerInput();

	if (IsKeyPressed(KEY_R))
		ResetWorld();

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

// Draw (placeholder graphics: flat colors) -----------------------------------------------------

update_status ModuleGame::PostUpdate()
{
	DrawTrack();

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

	return UPDATE_CONTINUE;
}

void ModuleGame::DrawTrack() const
{
	DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Color{ 40, 110, 55, 255 }); // grass

	// Road: a thick line for every piece of the centerline
	int n = track.GetPointCount();
	for (int i = 0; i < n; ++i)
	{
		Vector2 a = track.GetPoint(i);
		Vector2 b = track.GetPoint(i + 1);
		DrawLineEx(a, b, (float)(TRACK_ROAD_HALF_WIDTH * 2), Color{ 70, 70, 75, 255 });
		DrawCircleV(a, (float)TRACK_ROAD_HALF_WIDTH, Color{ 70, 70, 75, 255 });
	}

	// Walls
	for (int i = 0; i < TRACK_OUTER_POINTS; ++i)
	{
		int j = (i + 1) % TRACK_OUTER_POINTS;
		DrawLine(TRACK_OUTER_WALL[i * 2], TRACK_OUTER_WALL[i * 2 + 1], TRACK_OUTER_WALL[j * 2], TRACK_OUTER_WALL[j * 2 + 1], WHITE);
	}
	for (int i = 0; i < TRACK_INNER_POINTS; ++i)
	{
		int j = (i + 1) % TRACK_INNER_POINTS;
		DrawLine(TRACK_INNER_WALL[i * 2], TRACK_INNER_WALL[i * 2 + 1], TRACK_INNER_WALL[j * 2], TRACK_INNER_WALL[j * 2 + 1], WHITE);
	}

	// Start line
	Vector2 p = track.GetPoint(0);
	Vector2 l = track.GetNormalLeft(0);
	DrawLineEx(Vector2{ p.x + l.x * TRACK_ROAD_HALF_WIDTH, p.y + l.y * TRACK_ROAD_HALF_WIDTH },
			   Vector2{ p.x - l.x * TRACK_ROAD_HALF_WIDTH, p.y - l.y * TRACK_ROAD_HALF_WIDTH }, 4.0f, WHITE);
}
