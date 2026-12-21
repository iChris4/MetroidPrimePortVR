// SPDX-License-Identifier: GPL-3.0-or-later

#include "shader_compile_dialog.h"

#include "port_settings_file.h"
#include "settings_model.h"
#include "tab_context.h"

#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>

namespace PrimedGunLauncher {
namespace {

constexpr int kStopGraceMs = 5000;

class ShaderCompileDialog final : public QDialog {
public:
  ShaderCompileDialog(QWidget* parent, const LauncherPaths& paths, bool automatic)
      : QDialog(parent), m_paths(paths), m_automatic(automatic) {
    setWindowTitle(tr("Compile Shaders"));
    setModal(true);
    resize(460, 0);
    auto* layout = new QVBoxLayout(this);
    m_status = new QLabel(tr("Starting..."));
    m_status->setWordWrap(true);
    layout->addWidget(m_status);
    m_progress = new QProgressBar;
    m_progress->setRange(0, 0);
    layout->addWidget(m_progress);
    m_note = new QLabel(automatic
                            ? tr("The shaders are not compiled for this version and these settings yet, so the "
                                 "launcher compiles them now: the game will then start without waiting for "
                                 "them. Cancel to do it later; the game's next start compiles them first.")
                            : tr("The game's next start will load these shaders instead of waiting for them. "
                                 "Changing the graphics API, MSAA or the GPU needs another compile."));
    m_note->setWordWrap(true);
    m_note->setObjectName(QStringLiteral("PrimedGunMuted"));
    layout->addWidget(m_note);
    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    m_openLog = new QPushButton(tr("Open Log"));
    m_openLog->setVisible(false);
    m_button = new QPushButton(tr("Cancel"));
    buttons->addWidget(m_openLog);
    buttons->addWidget(m_button);
    layout->addLayout(buttons);
    connect(m_button, &QPushButton::clicked, this, [this] { OnButton(); });
    connect(m_openLog, &QPushButton::clicked, this, [this] { OpenFile(LogPath()); });
    m_killTimer = new QTimer(this);
    m_killTimer->setSingleShot(true);
    connect(m_killTimer, &QTimer::timeout, this, [this] {
      if (m_process != nullptr) {
        m_process->kill();
      }
    });
    QTimer::singleShot(0, this, [this] { Start(); });
  }

  bool Finished() const { return m_finished; }

protected:
  void reject() override {
    // Escape and the close box cancel the compile first.
    if (m_process != nullptr) {
      OnButton();
      return;
    }
    QDialog::reject();
  }

private:
  QString LogPath() const { return QDir(m_paths.userFolder).filePath(QStringLiteral("shader_compile.log")); }

  void Start() {
    m_log.setFileName(LogPath());
    m_log.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text);
    m_process = new QProcess(this);
    m_process->setProgram(m_paths.gameExe);
    m_process->setArguments({QStringLiteral("--compile-shaders")});
    m_process->setWorkingDirectory(m_paths.exeFolder);
    // Progress comes on stdout; the game's log lines (stderr) go to the file only.
    m_process->setProcessChannelMode(QProcess::SeparateChannels);
#if defined(Q_OS_WIN)
    // A console program: without this, a console window would open beside the dialog.
    m_process->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* args) {
      constexpr unsigned long kCreateNoWindow = 0x08000000;
      args->flags |= kCreateNoWindow;
    });
#endif
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this] { ReadOutput(); });
    connect(m_process, &QProcess::readyReadStandardError, this,
            [this] { m_log.write(m_process->readAllStandardError()); });
    connect(m_process, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus status) { OnFinished(exitCode, status); });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
      if (error == QProcess::FailedToStart && m_process != nullptr) {
        Fail(tr("The game could not be started:\n%1").arg(m_process->errorString()));
        m_process->deleteLater();
        m_process = nullptr;
      }
    });
    m_clock.start();
    m_process->start();
  }

  void ReadOutput() {
    m_pending += m_process->readAllStandardOutput();
    for (qsizetype end = m_pending.indexOf('\n'); end >= 0; end = m_pending.indexOf('\n')) {
      const QString line = QString::fromUtf8(m_pending.left(end)).trimmed();
      m_pending.remove(0, end + 1);
      m_log.write(line.toUtf8() + '\n');
      const QString prefix = QStringLiteral("compile-shaders: ");
      if (!line.startsWith(prefix)) {
        continue;
      }
      const QStringList words = line.mid(prefix.size()).split(QLatin1Char(' '), Qt::SkipEmptyParts);
      if (words.isEmpty()) {
        continue;
      }
      if (words[0] == QLatin1String("progress") && words.size() >= 3) {
        const int built = words[1].toInt();
        const int total = words[2].toInt();
        m_progress->setRange(0, std::max(total, 1));
        m_progress->setValue(built);
        const qint64 ms = m_clock.elapsed();
        QString eta;
        if (built > 0 && built < total && ms > 3000) {
          const qint64 left = ms * (total - built) / built / 1000;
          eta = tr(", about %1 s left").arg(left);
        }
        m_status->setText(tr("Compiling shaders: %1 of %2%3").arg(built).arg(total).arg(eta));
      } else if (words[0] == QLatin1String("done") && words.size() >= 3) {
        m_done = true;
        m_doneText = tr("%1 shaders ready in %2 s.").arg(words[1], words[2]);
      } else if (words[0] == QLatin1String("failed")) {
        m_failure = line.mid(prefix.size() + 7);
      }
    }
  }

  void OnFinished(int exitCode, QProcess::ExitStatus status) {
    m_killTimer->stop();
    ReadOutput();
    m_log.write(m_process->readAllStandardError());
    m_log.close();
    m_process->deleteLater();
    m_process = nullptr;
    if (m_cancelled) {
      QDialog::reject();
      return;
    }
    if (m_done && exitCode == 0 && status == QProcess::NormalExit) {
      m_finished = true;
      if (m_automatic) {
        // Nothing to read: the launcher's line beside Compile Shaders says they are compiled.
        accept();
        return;
      }
      m_progress->setRange(0, 1);
      m_progress->setValue(1);
      m_status->setText(tr("Done. %1").arg(m_doneText));
      m_button->setText(tr("Close"));
      return;
    }
    if (m_failure == QLatin1String("no graphics device")) {
      Fail(tr("No graphics device could be started. Update the graphics driver, then try again."));
    } else if (status == QProcess::CrashExit) {
      Fail(tr("The compile stopped unexpectedly."));
    } else {
      Fail(tr("The compile ended with code %1.").arg(exitCode));
    }
  }

  void Fail(const QString& text) {
    m_progress->setRange(0, 1);
    m_progress->setValue(0);
    m_status->setText(text);
    m_status->setObjectName(QStringLiteral("PrimedGunBad"));
    m_openLog->setVisible(true);
    m_button->setText(tr("Close"));
  }

  void OnButton() {
    if (m_process == nullptr) {
      m_finished ? accept() : QDialog::reject();
      return;
    }
    // WM_CLOSE to the game's hidden window: it stops between two shaders. What it built stays.
    m_cancelled = true;
    m_button->setEnabled(false);
    m_status->setText(tr("Stopping..."));
    m_process->terminate();
    m_killTimer->start(kStopGraceMs);
  }

  const LauncherPaths& m_paths;
  const bool m_automatic;
  QLabel* m_status = nullptr;
  QLabel* m_note = nullptr;
  QProgressBar* m_progress = nullptr;
  QPushButton* m_button = nullptr;
  QPushButton* m_openLog = nullptr;
  QTimer* m_killTimer = nullptr;
  QProcess* m_process = nullptr;
  QFile m_log;
  QByteArray m_pending;
  QElapsedTimer m_clock;
  QString m_doneText;
  QString m_failure;
  bool m_done = false;
  bool m_finished = false;
  bool m_cancelled = false;
};

} // namespace

QString ShaderCompileSignature(const LauncherPaths& paths, const SettingsModel& model) {
  const QFileInfo exe(paths.gameExe);
  // Per-pixel lighting is set in the game's F1 options, not here: read from the file.
  PortSettingsFile file;
  const bool loaded = file.Load(ToPath(paths.settingsFile));
  const auto stored = [&](std::string_view key) {
    const auto value = loaded ? file.Get(key) : std::nullopt;
    return QString::fromStdString(value.value_or(std::string()));
  };
  return QStringLiteral("%1-%2|%3|%4|%5|%6%7")
      .arg(exe.size())
      .arg(exe.lastModified().toMSecsSinceEpoch())
      .arg(QString::fromStdString(model.Value("graphics_backend")))
      .arg(QString::fromStdString(model.Value("msaa")))
      .arg(QString::fromStdString(model.Value("vr_enabled")))
      .arg(stored("per_pixel_lighting"))
      .arg(stored("original_experience"));
}

bool RunShaderCompile(QWidget* parent, const LauncherPaths& paths, bool automatic) {
  ShaderCompileDialog dialog(parent, paths, automatic);
  dialog.exec();
  return dialog.Finished();
}

QString ShadersReadyMarker(const LauncherPaths& paths) {
  return QDir(paths.userFolder).filePath(QStringLiteral("shaders-ready.txt"));
}

} // namespace PrimedGunLauncher
