#define main showeqApplicationMain
#include "../src/main.cpp"
#undef main
#include <QTemporaryDir>
#include <QTimer>
#include <QDockWidget>
#include <QFile>
#include <QLabel>
#include <QPushButton>
#include "mapicondialog.h"
#include <pcap/pcap.h>
#include <cstdio>

static void scheduleChecks()
{
  QTimer::singleShot(300, [] {
    EQInterface* mainWindow = nullptr;
    for (QWidget* w : QApplication::topLevelWidgets())
      if ((mainWindow = qobject_cast<EQInterface*>(w))) break;
    if (!mainWindow) std::exit(10);
    for (const char* slot : {"toggle_view_ExpWindow", "toggle_view_CombatWindow"})
    {
      if (!QMetaObject::invokeMethod(mainWindow, slot, Qt::DirectConnection)) std::exit(11);
    }
    MapIconDialog iconDialog(mainWindow);
    iconDialog.show();
    auto* closeButton = iconDialog.findChild<QPushButton*>("m_close");
    if (!closeButton) std::exit(18);
    closeButton->click();
    if (iconDialog.isVisible()) std::exit(19);
    int visible = 0;
    for (auto* dock : mainWindow->findChildren<QDockWidget*>())
      if ((dock->objectName() == "Experience" || dock->objectName() == "Combat") && dock->isVisible())
      {
        if (!dock->widget() || dock->grab().isNull() || !dock->isFloating()) std::exit(12);
        const QImage image = dock->grab().toImage();
        QSet<QRgb> colors;
        for (int y = 0; y < image.height(); y += 4)
          for (int x = 0; x < image.width(); x += 4)
            colors.insert(image.pixel(x, y));
        if (colors.size() < 10) std::exit(16);
        for (auto* label : dock->findChildren<QLabel*>())
          if (label->text().compare("nan", Qt::CaseInsensitive) == 0 ||
              label->text().compare("inf", Qt::CaseInsensitive) == 0) std::exit(17);
        ++visible;
        dock->close();
      }
    if (visible != 2) std::exit(13);
    std::puts("Experience and Combat open, render, float and close successfully");
    mainWindow->close();
    QCoreApplication::quit();
  });
}
Q_COREAPP_STARTUP_FUNCTION(scheduleChecks)
int main(int argc, char** argv)
{
  QTemporaryDir home;
  if (!home.isValid()) return 15;
  qputenv("HOME", home.path().toUtf8());
  QDir().mkpath(home.path() + "/.showeq");
  for (const char* name : {"seqdef.xml", "zoneopcodes.xml", "worldopcodes.xml"})
    QFile::copy(QString(SHOWEQ_SOURCE_DIR) + "/conf/" + name, home.path() + "/.showeq/" + name);
  const QByteArray file = (home.path() + "/empty.pcap").toUtf8();
  pcap_t* capture = pcap_open_dead(DLT_EN10MB, 65535);
  auto* dump = pcap_dump_open(capture, file.constData());
  if (!dump) return 14;
  pcap_dump_close(dump); pcap_close(capture);
  QByteArray argument = "--playback-tcpdump-filename=" + file;
  char* args[] = {argv[0], argument.data(), nullptr};
  return showeqApplicationMain(2, args);
}
