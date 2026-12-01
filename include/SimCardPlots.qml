pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Lidar.Charts

QtObject {
    id: root
    required property SimCardDevice device
    readonly property var chartParameters: device.chartParameters()
    readonly property list<Page> pages: [
        Page {
            title: qsTr("功率谱")
            contentItem: SurfaceView {
                id: surface
                plot: SimCardSpectrum { configuration: surface.plotConfiguration }
                specification: root.chartParameters.plotConfiguration
                Connections {
                    target: root.device
                    function onChannelsReady(channels) { surface.updateSpectrum(channels) }
                }
            }
        },
        Page {
            title: qsTr("径向风")
            contentItem: Wind2DView {
                id: wind
                windPlot: SimCardRadialWind { configuration: wind.windConfiguration }
                cnrPlot: SimCardCNR { configuration: wind.cnrConfiguration }
                specification: root.chartParameters.plotConfiguration
                Connections {
                    target: root.device
                    function onChannelsReady(channels) { wind.updateWS(channels); wind.updateCNR(channels) }
                }
            }
        },
        Page {
            title: qsTr("风廓线")
            contentItem: SimCardWindBarb {
                id: barb
                readonly property var spec: root.chartParameters.plotConfiguration
                configuration: ({ heightBins: spec.rows, minHeight: spec.rangeStart, maxHeight: spec.rangeStop,
                    capacity: spec.barbCapacity, columnSeconds: spec.barbColumn })
                Connections {
                    target: root.device
                    function onProfilesReady(profiles) { barb.appendProfiles(profiles) }
                }
            }
        },
        Page {
            title: qsTr("风场真值")
            contentItem: SimTruthWindBarb {
                id: truth
                objectName: "truthChart"
                configuration: root.chartParameters.truthConfiguration
                Connections {
                    target: root.device
                    function onTruthReady(profile) { truth.appendFrame(profile) }
                }
                Component.onCompleted: root.device.publishTruth()
            }
        }
    ]
}
