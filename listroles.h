#ifndef LISTROLES_H
#define LISTROLES_H

#include <Qt>

// What the list models hand to the delegates that draw the rows (tabledelegate.cpp).
// All values are plain text: no markup is ever interpreted in the lists.
namespace ListRole
{
enum : int {
  Title = Qt::UserRole + 1,  // mail: sender name (or address); reminder: subject
  Detail,                    // mail: sender address when a name is shown
  Subject,                   // mail: subject
  Body,                      // mail: start of the text
  Time,                      // mail: date; reminder: time range
  Status,                    // reminder: "In 15 minutes" / "Overdue by ..."
  Overdue                    // reminder: true once it has started
};
}

#endif // LISTROLES_H
