#include "Globals.h"
#include "Application.h"
#include "ModuleWindow.h"
#include "ModuleRender.h"
#include <math.h>

ModuleRender::ModuleRender(Application* app, bool start_enabled) : Module(app, start_enabled)
{
    background = Color{ 8, 8, 20, 255 };
}

// Destructor
ModuleRender::~ModuleRender()
{}

// Called before render is available
bool ModuleRender::Init()
{
	LOG("Creating Renderer context");
	bool ret = true;

	return ret;
}

// PreUpdate: clear buffer
update_status ModuleRender::PreUpdate()
{
	return UPDATE_CONTINUE;
}

// Update: debug camera
update_status ModuleRender::Update()
{
    // NOTE: This function setups render batching system for
    // maximum performance, all consecutive Draw() calls are
    // not processed until EndDrawing() is called
    BeginDrawing();
    ClearBackground(background);

	return UPDATE_CONTINUE;
}

// PostUpdate present buffer to screen
update_status ModuleRender::PostUpdate()
{
    // Draw everything in our batch!
    EndDrawing();

	return UPDATE_CONTINUE;
}

// Called before quitting
bool ModuleRender::CleanUp()
{
	return true;
}

void ModuleRender::SetBackgroundColor(Color color)
{
	background = color;
}

// Draw to screen
bool ModuleRender::Draw(Texture2D texture, int x, int y, const Rectangle* section, const Rectangle source, double angle, int pivot_x, int pivot_y) const
{
	bool ret = true;

	float scale = 1.0f;
    Vector2 origin = { (float)x, (float)y };
    //Rectangle rect = { 0.f, 0.f, (float)texture.width, (float)texture.height };

    Rectangle src;
    if (section != NULL)
    {
        src = *section;
    }
    else
    {
        src = source;
    }
    
    Rectangle dest =
    {
        (float)x * scale + camera.x,
        (float)y * scale + camera.y,
        fabsf(src.width)* scale,
        fabsf(src.height)* scale
    };

    origin.x = (float)(pivot_x) * scale;
    origin.y = (float)(pivot_y) * scale;

	//rect.width *= scale;
	//rect.height *= scale;

    //DrawTexture(texture, position.x, position.y, WHITE);
    DrawTexturePro(texture, source, dest, origin, angle, WHITE);


	return ret;
}

bool ModuleRender::DrawText(const char * text, int x, int y, Font font, int spacing, Color tint) const
{
    bool ret = true;

    Vector2 position = { (float)x, (float)y };

    DrawTextEx(font, text, position, (float)font.baseSize, (float)spacing, tint);

    return ret;
}
