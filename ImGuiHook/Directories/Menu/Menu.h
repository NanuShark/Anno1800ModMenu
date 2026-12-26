#pragma once

class Menu
{
public:
	void Tick();
	bool TogglePressed();
	void Render(bool* p_open, const char* renderer);
	bool isWindowHovered;
	bool isItemHovered;
};