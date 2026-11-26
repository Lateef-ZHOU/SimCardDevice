#include "DAQFamily/DAQFrames.h"
#include <optional>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQmlComponent>
#include <QQmlListReference>
#include <QtQml/QQmlExtensionPlugin>
#include <QDebug>
#include <memory>
#include <QPointer>
#include "DeviceBase.h"
#include "DAQFamily/DAQDevice.h"
#include "SimCardDevice.h"
Q_IMPORT_QML_PLUGIN(LidarUIPlugin)
Q_IMPORT_QML_PLUGIN(LidarChartsPlugin)
Q_IMPORT_QML_PLUGIN(LidarTaskUIPlugin)
Q_IMPORT_QML_PLUGIN(LidarSimCardDevicePlugin)
template<class Channels, std::size_t... I>
Channels sampleChannels(std::index_sequence<I...>)
{
    const auto channel = []<class C>() {
        using S = std::remove_const_t<typename decltype(C::spectrum)::element_type>;
        auto spectrum = std::make_unique<S>();
        std::fill(spectrum->begin(), spectrum->end(), 1.0);
        std::shared_ptr<const S> shared = std::move(spectrum);
        auto radial = RadialWindCalculation::Calc(*shared);
        return C{"probe", shared, std::move(radial.ws), std::move(radial.cnr)};
    };
    return std::make_shared<typename Channels::element_type>(channel.template operator()<std::tuple_element_t<I, typename Channels::element_type>>()...);
}
int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QQmlEngine engine;
    bool warned = false;
    QObject::connect(&engine, &QQmlEngine::warnings, &engine, [&](const auto &) { warned = true; });
    for (const bool simOnly : {false, true}) {
        QQmlComponent component(&engine);
        component.setData(simOnly ? "import Lidar.SimCard\nSimCardSimOnlyModule { gimbal: null }" : "import Lidar.SimCard\nSimCardModule { gimbals: [] }", QUrl());
        std::unique_ptr<QObject> page(component.create());
        if (!page) { qCritical() << component.errors(); return 1; }
        const QQmlListReference charts(page.get(), "mainPages");
        const QQmlListReference sections(page.get(), "sections");
        if (charts.count() < 1 || sections.count() < 1) return 2;
        if (page->property("name").toString().isEmpty()) return 3;
        if (simOnly) {
            if (sections.count() != 2) return 7;
            if (page->metaObject()->indexOfProperty("save") >= 0 ||
                page->metaObject()->indexOfProperty("saveDir") >= 0 ||
                page->metaObject()->indexOfProperty("pickedCards") >= 0) return 8;
        }

        QObject *backend = nullptr;
        int backends = 0;
        for (auto *child : page->children()) {
            if (QByteArray(child->metaObject()->className()) == "SimCardDevice") {
                backend = child;
                ++backends;
            }
        }
        if (backends != 1 || backend->parent() != page.get()) return 5;
        // 设备与采集卡族是同一个对象：family 即后端本身，可交叉转换到纯 C++ 族基。
        if (page->property("family").value<QObject *>() != backend || !dynamic_cast<DAQFamily *>(backend)) return 7;
        // 官邸信号经页面接线交给图窗；参数类型与图窗入口不符时 QML 会报警告（warned）。
        for (int channel = 0; channel < 1; ++channel) {
            Q_EMIT qobject_cast<SimCardDevice *>(backend)->channelsReady(sampleChannels<SimCardChannels>(std::make_index_sequence<std::tuple_size_v<typename SimCardChannels::element_type>>{}));
            SimCardProfiles profiles;
            std::apply([&](auto &...p) {
                ((p.profile = std::make_shared<typename decltype(p.profile)::element_type>(
                    std::chrono::system_clock::now(), 30.0)), ...);
            }, profiles);
            Q_EMIT qobject_cast<SimCardDevice *>(backend)->profilesReady(profiles);
        }
        auto *card = qobject_cast<SimCardDevice *>(backend);
        if (!card) return 9;
        std::vector<SimTruthFrame> truth;
        const auto truthConnection = QObject::connect(card, &SimCardDevice::truthReady, &app,
            [&](SimTruthFrame profile) { truth.push_back(std::move(profile)); });
        card->captureScene();
        card->publishTruth();
        if (truth.size() != 2 || !truth[0] || !truth[1]
            || static_cast<const RxTime &>(*truth[0]) != static_cast<const RxTime &>(*truth[1])
            || truth[0]->data() != truth[1]->data()
            || truth[0]->size() != static_cast<std::size_t>(card->rows())) return 10;
        QObject::disconnect(truthConnection);
        const QPointer<QObject> lifetime(backend);
        app.processEvents();
        page.reset();
        if (lifetime) return 6;
        if (!LidarForward::hasValidGrid(*truth[0]) || !LidarForward::windAt(*truth[0], truth[0]->start())) return 11;
    }
    return warned ? 4 : 0;
}
