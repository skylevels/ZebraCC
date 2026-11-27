// Builds a Windows .ico from an SVG, with PNG images at the sizes Windows asks for
// (Explorer, taskbar, Alt+Tab, start menu tiles):
//
//     makeico.exe icons\tray-ok.svg zebra.ico
#include <QBuffer>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>
#include <QTextStream>
#include <QtEndian>

int main(int argc, char *argv[])
{
  QGuiApplication app(argc, argv);
  QTextStream out(stdout);
  if (argc < 3) {
    out << "usage: makeico <input.svg> <output.ico>\n";
    return 1;
  }
  QSvgRenderer svg(QString::fromLocal8Bit(argv[1]));
  if (!svg.isValid()) {
    out << "cannot read " << argv[1] << "\n";
    return 1;
  }

  const QList<int> sizes = {16, 20, 24, 32, 40, 48, 64, 256};
  QList<QByteArray> images;
  for (int size : sizes) {
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    svg.render(&p, QRectF(0, 0, size, size));
    p.end();
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.convertToFormat(QImage::Format_ARGB32).save(&buffer, "PNG");
    images.append(png);
  }

  // ICONDIR, then one ICONDIRENTRY per image, then the PNG data.
  QByteArray ico;
  auto put16 = [&ico](quint16 v) { const quint16 le = qToLittleEndian(v); ico.append(reinterpret_cast<const char *>(&le), 2); };
  auto put32 = [&ico](quint32 v) { const quint32 le = qToLittleEndian(v); ico.append(reinterpret_cast<const char *>(&le), 4); };
  put16(0);
  put16(1);
  put16(quint16(sizes.size()));
  quint32 offset = 6 + 16 * quint32(sizes.size());
  for (int i = 0; i < sizes.size(); ++i) {
    const int size = sizes.at(i);
    ico.append(char(size >= 256 ? 0 : size));   // width, 0 means 256
    ico.append(char(size >= 256 ? 0 : size));   // height
    ico.append(char(0));                        // colours in palette
    ico.append(char(0));                        // reserved
    put16(1);                                   // colour planes
    put16(32);                                  // bits per pixel
    put32(quint32(images.at(i).size()));
    put32(offset);
    offset += quint32(images.at(i).size());
  }
  for (const QByteArray &png : images)
    ico.append(png);

  QFile file(QString::fromLocal8Bit(argv[2]));
  if (!file.open(QIODevice::WriteOnly) || file.write(ico) != ico.size()) {
    out << "cannot write " << argv[2] << "\n";
    return 1;
  }
  out << argv[2] << ": " << sizes.size() << " images, " << ico.size() << " bytes\n";
  return 0;
}
