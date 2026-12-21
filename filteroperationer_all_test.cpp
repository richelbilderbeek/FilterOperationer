// Tests all classes and dialogs, used to measure the code coverage
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <boost/numeric/ublas/matrix.hpp>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QImage>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>

#include "qtfilteroperationermaindialog.h"
#include "qtfilteroperationermenudialog.h"
#include "filteroperationermaindialog.h"
#include "filteroperationermenudialog.h"

namespace {

int n_errors = 0;

void check(const bool condition, const std::string& description)
{
  if (!condition)
  {
    std::cerr << "Test failed: " << description << '\n';
    ++n_errors;
  }
}

const std::string source_filename = "filteroperationer_test_source.png";
const std::string not_an_image_filename = "filteroperationer_test_not_an_image.txt";
const std::string result_filename = "filteroperationer_test_result.png";

/// An image of 4x4 pixels with a horizontal edge
QImage create_source()
{
  QImage image(4, 4, QImage::Format_RGB32);
  for (int y = 0; y != 4; ++y)
  {
    for (int x = 0; x != 4; ++x)
    {
      image.setPixel(x, y, y < 2 ? qRgb(0, 0, 0) : qRgb(255, 255, 255));
    }
  }
  return image;
}

void test_main_dialog()
{
  boost::numeric::ublas::matrix<double> filter(3, 3);
  for (int y = 0; y != 3; ++y)
  {
    for (int x = 0; x != 3; ++x)
    {
      filter(y, x) = y == 0 ? -1.0 : y == 2 ? 1.0 : 0.0;
    }
  }
  const QImage result = ribi::FilterOperationerMainDialog::DoFilterOperation(QPixmap::fromImage(create_source()), filter).toImage();
  check(result.width() == 4 && result.height() == 4, "The result has the size of the source");
  check(qRed(result.pixel(1, 1)) > qRed(result.pixel(1, 3)), "The edge is detected");
}

void test_menu_dialog()
{
  ribi::FilterOperationerMenuDialog d;
  for (const std::string arg: {"--about", "--help", "--history", "--licence", "--version"})
  {
    check(d.Execute( {"FilterOperationer", arg} ) == 0, "Command-line argument " + arg);
  }
  check(d.Execute( {"FilterOperationer"} ) == 0, "Without arguments, show the help");
  check(d.Execute( {"FilterOperationer", "-x"} ) == 1, "Unknown argument");
}

/// The filenames to select in the next file dialogs.
/// An empty filename cancels the file dialog
std::deque<std::string> filenames_to_select;

/// Handle every modal dialog regularly, so that a modal dialog does not block the test:
/// a file dialog selects the next filename, any other dialog is closed
void handle_modal_dialogs_regularly()
{
  QTimer * const timer = new QTimer(qApp);
  QObject::connect(timer, &QTimer::timeout, []()
    {
      QWidget * const w = QApplication::activeModalWidget();
      if (!w) return;
      QFileDialog * const file_dialog = qobject_cast<QFileDialog*>(w);
      if (file_dialog && !filenames_to_select.empty() && !filenames_to_select.front().empty())
      {
        // Type the filename, as a file dialog may not have read its folder yet
        file_dialog->findChild<QLineEdit*>("fileNameEdit")->setText(
          QDir::current().absoluteFilePath(filenames_to_select.front().c_str())
        );
        filenames_to_select.pop_front();
        static_cast<QDialog*>(file_dialog)->accept();
        return;
      }
      if (file_dialog && !filenames_to_select.empty()) filenames_to_select.pop_front();
      w->close();
    }
  );
  timer->start(100);
}

void test_qt_main_dialog()
{
  create_source().save(source_filename.c_str());
  {
    std::ofstream f(not_an_image_filename);
    f << "Not an image\n";
  }
  ribi::QtFilterOperationerMainDialog d;
  d.show();
  // Saving before filtering does nothing
  filenames_to_select = { result_filename };
  d.findChild<QPushButton*>("button_save")->click();
  check(!QFile::exists(result_filename.c_str()), "Nothing is saved before filtering");
  // Change the size of the filter and change it back
  for (const std::string name: {"box_filter_cols", "box_filter_rows"})
  {
    QSpinBox * const box = d.findChild<QSpinBox*>(name.c_str());
    box->setValue(box->value() + 1);
    box->setValue(box->value() - 1);
  }
  // Cancel loading, load something that is not an image, then load an image twice
  filenames_to_select = { "", not_an_image_filename, source_filename, source_filename };
  for (int i = 0; i != 4; ++i) d.findChild<QPushButton*>("button_load")->click();
  d.findChild<QPushButton*>("button_do")->click();
  d.findChild<QPushButton*>("button_do")->click();
  // Cancel saving, then save
  filenames_to_select = { "", result_filename };
  d.findChild<QPushButton*>("button_save")->click();
  d.findChild<QPushButton*>("button_save")->click();
  check(QFile::exists(result_filename.c_str()), "The result is saved");
  check(filenames_to_select.empty(), "All file dialogs are shown");
}

void test_qt_menu_dialog()
{
  ribi::QtFilterOperationerMenuDialog d;
  d.show();
  d.findChild<QPushButton*>("button_about")->click();
  d.findChild<QPushButton*>("button_start")->click();
  check(d.isVisible(), "The menu is visible");
  d.findChild<QPushButton*>("button_quit")->click();
  check(!d.isVisible(), "Quit closes the menu");
}

} //~namespace

int main(int argc, char * argv[])
{
  test_menu_dialog();

  QApplication app(argc, argv);
  handle_modal_dialogs_regularly();
  test_main_dialog();
  test_qt_main_dialog();
  test_qt_menu_dialog();

  for (const std::string& filename: {source_filename, not_an_image_filename, result_filename})
  {
    std::remove(filename.c_str());
  }

  if (n_errors != 0)
  {
    std::cerr << n_errors << " test(s) failed\n";
    return EXIT_FAILURE;
  }
  std::cout << "All tests passed\n";
  return EXIT_SUCCESS;
}
