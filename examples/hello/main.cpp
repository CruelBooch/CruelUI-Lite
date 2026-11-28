#include <windows.h>

#include <memory>
#include <string>
#include <iostream>

#include "crui/crui.h"


//int APIENTRY wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) 

int main()
{
	crui::Application application;
	crui::Window window(640, 480, "My App");

	crui::setFocusRingsEnabled(false);

	window.setBackdropMaterial(crui::BackdropMaterial::Acrylic);

	crui::App app(window);
	app.title("标题");
	app.text("正文");

	int flag = 0;
	auto& btn1 = app.button("btn1", [&flag]() {
		flag += 1;
		std::cout << flag << std::endl;
		});
	auto& text1 = app.text("点击次数: " + std::to_string(flag));
	btn1.clicked.connect([&text1, &flag]() {
		text1.setText("点击次数: " + std::to_string(flag));
		});

	auto& date = app.add<crui::DatePicker>(
		crui::CalendarDate{ 2026, 11, 28 });

	auto& label = app.text("请选择日期");

	date.dateChanged.connect([&label](crui::CalendarDate selected) {
		char buffer[32];
		std::snprintf(buffer,
			sizeof(buffer),
			"%04d-%02d-%02d",
			selected.year,
			selected.month,
			selected.day);
		
		label.setText(buffer);
		});

	auto& color = app.add<crui::ColorPicker>(crui::Color::hex(0x5B8CFF));		
	crui::Theme::setAccent(color.color());

	color.colorChanged.connect([](crui::Color newColor) {
			crui::Theme::setAccent(newColor);
		});

	return app.run();
}
