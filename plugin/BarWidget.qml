import QtQuick
import Quickshell
import Quickshell.Io
import qs.Commons
import qs.Commons as Commons
import qs.Ui
import "Status.js" as Status

// The focus under way in Omastudy: the time left, or today's progress when
// nothing runs. Left click brings the app up, right click pauses or resumes.
BarWidget {
  id: root
  moduleName: "io.github.rlimapro.omastudy"
  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight

  // The language picked in the app, which may not be the desktop's. With
  // "Follow the system" the app's file is a link to Omarchy's own.
  FileView {
    id: languageFile
    path: Quickshell.env("HOME") + "/.local/state/omastudy/language"
    watchChanges: true
    printErrors: false
    blockLoading: true
    onFileChanged: reload()
  }
  readonly property string language: languageFile.text().trim() || Commons.I18n.language
  FileView {
    id: catalogFile
    path: Qt.resolvedUrl("i18n/" + Status.catalog(root.language) + ".json").toString().replace(/^file:\/\//, "")
    printErrors: false
    blockLoading: true
  }
  QtObject {
    id: strings
    readonly property var all: Status.words(catalogFile.text())
    function t(key) { return Status.word(all, key, 2) }
    function tn(key, count) { return Status.word(all, key, count) }
  }

  property var status: Status.closed()
  property double now: Date.now()
  readonly property var session: status.session
  readonly property bool counting: !!(session && session.running)

  FileView {
    id: file
    path: (Quickshell.env("XDG_RUNTIME_DIR") || "/tmp") + "/omastudy-bar.json"
    watchChanges: true
    printErrors: false
    onFileChanged: reload()
    onLoaded: { root.now = Date.now(); root.status = Status.parse(text(), root.now) }
    onLoadFailed: root.status = Status.closed()
  }

  // Seconds only while a clock runs; otherwise a look now and then, so that a
  // file an app left behind when it crashed is soon read as closed.
  // Each tick is armed for the next whole second of the app's clock rather
  // than repeating: a repeating coarse timer drifts and, while the shell is
  // idle, gets bunched, so the seconds stalled and then leapt.
  Timer {
    id: tick
    repeat: false
    running: root.status.open && !(root.bar && root.bar.sessionLocked)
    // Restarting turns `running` off and on, which calls arm() again.
    property bool arming: false
    function arm() {
      if (arming) return
      arming = true
      var step = root.counting ? 1000 : 60000
      var gone = (Date.now() - root.status.at) % step
      interval = Math.max(20, step - gone + 5)
      if (running) restart()
      arming = false
    }
    onTriggered: {
      root.now = Date.now()
      if (Date.now() - root.status.at > Status.Stale)
        file.reload()
      arm()
      restart()
    }
    onRunningChanged: if (running) arm()
  }
  onCountingChanged: tick.arm()
  onStatusChanged: tick.arm()

  readonly property int secs: Status.seconds(session, status.at, now)
  readonly property bool resting: !!session && session.phase !== "" && session.phase !== "focus"

  readonly property string glyph: !session ? "󱓷" : session.paused ? "󰏤" : resting ? "󰅶" : "󰔟"
  readonly property string label: !status.open ? ""
    : session ? Status.clock(secs)
    : status.planned > 0 ? strings.t("bar.progress").arg(Commons.I18n.formatNumber(status.done)).arg(Commons.I18n.formatNumber(status.planned))
    : ""

  readonly property string tooltip: {
    if (!status.open) return strings.t("tip.closed")
    var lines = []
    if (session) {
      lines.push((session.paused ? strings.t("tip.paused") : resting ? strings.t("tip.break") : strings.t("tip.focus")).arg(session.title))
      if (session.subject) lines.push(session.subject)
      if (session.of > 1) lines.push(strings.t("tip.focusOf").arg(session.focus).arg(session.of))
    } else if (status.next) {
      lines.push(strings.t("tip.next").arg(status.next.title))
      if (status.next.detail) lines.push(status.next.detail)
    } else if (status.planned > 0) {
      lines.push(strings.t("tip.allDone"))
    }
    if (status.planned > 0) lines.push(strings.tn("tip.today", status.planned).arg(status.done).arg(status.planned))
    lines.push(session ? strings.t("tip.hintSession") : strings.t("tip.hint"))
    return lines.join("\n")
  }

  function show() {
    // A second launch hands over to the one open, or opens the app.
    Quickshell.execDetached(["omastudy"])
  }
  function toggle() {
    if (session)
      Quickshell.execDetached(["gdbus", "call", "--session", "--dest", "org.omastudy.Omastudy", "--object-path", "/org/omastudy/Omastudy",
                               "--method", "org.omastudy.Omastudy.Toggle"])
  }

  WidgetButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    text: root.label ? root.glyph + " " + root.label : root.glyph
    active: !!root.session && root.session.paused
    tooltipText: root.tooltip
    onPressed: function(mouseButton) {
      if (mouseButton === Qt.RightButton) root.toggle()
      else root.show()
    }
  }

  // omarchy-shell io.github.rlimapro.omastudy toggle (bindable to a key).
  ShellIpc {
    target: "io.github.rlimapro.omastudy"

    function show(): void { root.show() }
    function toggle(): void { root.toggle() }
  }
}
