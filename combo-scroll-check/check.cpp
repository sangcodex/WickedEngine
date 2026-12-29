#include "WickedEngine.h"
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <cstdio>
#include <string>

// Use the engine input state without reading or injecting desktop events.
#define CGEventSourceKeyState(source, key) false
#define CGEventSourceButtonState(source, button) false
#include "wiInput.cpp"
#undef CGEventSourceKeyState
#undef CGEventSourceButtonState

struct Menu
{
	wi::Canvas canvas;
	wi::gui::GUI gui;
	wi::gui::ComboBox box;
	int index = -1;
	uint64_t data = 0;
	std::string text;

	Menu(float y = 30)
	{
		wi::input::inputs.clear();
		canvas.init(600, 900, 192);
		box.Create("New:");
		box.SetFixedDropWidth(200);
		box.SetDropArrowEnabled(false);
		box.SetMaxVisibleItemCount(16);
		box.SetSize({32, 22});
		box.SetPos({40, y});

		// Editor.cpp, newEntityCombo at 501a756, without the icon suffixes.
		const char* labels[] = {
			"Transform", "Parent", "Material", "Point Light", "Rectangle Light",
			"Spot Light", "Directional Light", "Environment Probe", "Force", "Ocean Exclusion",
			"Decal", "Sound", "Video", "Weather", "Emitter", "HairParticle", "Camera",
			"Cube", "Plane", "Sphere", "Animation", "Script", "Collider", "Terrain",
			"Sprite", "Font", "Voxel Grid", "Metadata", "Constraint", "Spline",
		};
		for (const char* label : labels)
			box.AddItem(label, 1000 + box.GetItemCount());
		box.SetSelectedWithoutCallback(-1);
		box.OnSelect([this](const wi::gui::EventArgs& args) {
			index = args.iValue;
			data = args.userdata;
			text = args.sValue;
		});
		gui.AddWidget(&box);

		idle(64, y + 10);
		frame(64, y + 10, true);
		idle(64, y + 10);
	}

	void frame(float x, float y, bool down = false, float wheel = 0)
	{
		using namespace wi::input;
		mouse = {};
		mouse.position = {x, y};
		mouse.left_button_press = down;
		mouse.delta_wheel = wheel;
		if (down)
		{
			for (auto& input : inputs)
				++input.second;
		}
		else
		{
			inputs.clear();
		}
		gui.Update(canvas, 1.0f / 60);
	}

	void idle(float x, float y)
	{
		for (int i = 0; i < 3; ++i)
			frame(x, y);
	}

	void type(const std::string& query, float x = 280, float y = 420)
	{
		for (char c : query)
			wi::gui::TextInputField::AddInput(c);
		idle(x, y);
	}

	bool pick(const char* test, float y, int expected, const char* label)
	{
		idle(68, y);
		frame(68, y, true);
		bool ok = index == expected && data == 1000u + expected && text == label;
		std::printf("%s  %s  index %d  label '%s'  data %llu\n",
			ok ? "PASS" : "FAIL", test, index, text.c_str(), (unsigned long long)data);
		return ok;
	}
};

int main()
{
	wi::font::Initialize();
	wi::input::initialized.store(true);
	int failures = 0;
	{
		Menu menu;
		menu.type("e");
		menu.frame(52, 120, false, -100);
		failures += !menu.pick("wheel", 382, 29, "Spline");
	}
	{
		Menu menu;
		menu.type("e");
		menu.idle(252, 82);
		menu.frame(252, 82, true);
		menu.frame(252, 386, true);
		menu.idle(252, 386);
		failures += !menu.pick("drag", 382, 29, "Spline");
	}
	{
		Menu menu;
		menu.idle(252, 82);
		menu.type("light", 252, 82);
		failures += !menu.pick("hidden scrollbar", 82, 3, "Point Light");
	}
	{
		Menu menu(392);
		menu.type("spline");
		failures += !menu.pick("near bottom edge", 381, 29, "Spline");
	}
	return failures == 0 ? 0 : 1;
}
