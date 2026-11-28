#include <windows.h>

#include <string>
#include <utility>
#include <vector>

#include "crui/crui.h"

int APIENTRY wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    crui::Application application;
    crui::Window window(560, 700, "CruelUI Lite - 简洁 Demo");

    crui::TrayIcon tray(window);
    tray.setTooltip("CruelUI Lite");
    std::vector<crui::TrayMenuItem> menu;
    menu.push_back({"显示 / 隐藏", [&window] {
                        if (window.isVisible()) {
                            window.hide();
                        } else {
                            window.show();
                        }
                    }});
    menu.push_back({"", {}, true});
    menu.push_back({"退出", [&window] { window.close(); }});
    tray.setMenu(std::move(menu));
    window.setCloseToTray(tray.show());

    return crui::run(window, [&window](crui::App& app) {
        app.title("CruelUI Lite");
        app.text("一个窗口，少量控件，够用就好。");

        window.setCaptionButtonVisible(crui::CaptionButton::Maximize, false);

        auto& name = app.input("输入名字");
        auto& notify = app.toggle("启用通知", true);
        auto& intensity = app.slider(0.65f);
        auto& progress = app.progress(0.65f);
        auto& status = app.text("就绪");

        intensity.valueChanged.connect(
            [&progress](float value) { progress.setValue(value); });

        app.button("应用", [&status, &name, &notify] {
            const std::string who = name.text().empty() ? "匿名" : name.text();
            status.setText(notify.checked() ? "已应用：" + who : "通知已关闭");
        });
        app.button("隐藏到托盘", [&window] { window.hide(); });

        });
}
