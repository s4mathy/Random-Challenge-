#include "update.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/MDPopup.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>

using namespace geode::prelude;

namespace rc {
    static constexpr auto REPO = "s4mathy/Random-Challenge-";

    static void failed(bool manual) {
        if (manual) Notification::create("No se pudo revisar. Prueba luego.", NotificationIcon::Error, 2.f)->show();
    }

    void checkUpdate(bool manual) {
        static bool checked = false;
        if (!manual && checked) return;
        checked = true;

        web::WebRequest request;
        request.userAgent("random-challenge");
        request.timeout(std::chrono::seconds(10));
        async::spawn(
            request.get(fmt::format("https://api.github.com/repos/{}/releases/latest", REPO)),
            [manual](web::WebResponse response) {
                if (!response.ok()) return failed(manual);
                auto json = response.json();
                if (!json) return failed(manual);
                auto data = json.unwrap();
                auto tag = data["tag_name"].asString().unwrapOr("");
                auto latest = VersionInfo::parse(tag);
                if (!latest || !(latest.unwrap() > Mod::get()->getVersion())) {
                    if (manual) Notification::create("Ya tienes la ultima version", NotificationIcon::Success, 2.f)->show();
                    return;
                }
                auto notes = data["body"].asString().unwrapOr("");
                MDPopup::create(
                    "Nueva version",
                    fmt::format("Hay una version nueva: **{}**. Tienes la {}.\n\n{}",
                        tag, Mod::get()->getVersion().toVString(), notes),
                    "Luego", "Descargar",
                    [tag](bool download) {
                        if (download) web::openLinkInBrowser(
                            fmt::format("https://github.com/{}/releases/tag/{}", REPO, tag));
                    }
                )->show();
            }
        );
    }
}
