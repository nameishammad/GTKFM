#ifndef COMPUTERVIEW_H
#define COMPUTERVIEW_H

#include "app.h"

/* "Computer" location ka card-style page (UOS/Deepin file manager jaisa):
 * upar "My Directories" (Desktop, Videos, Music...) ke card, neeche "Disks"
 * ke card jin mein usage bar hoti hai. fileview_create() isay ek GtkStack
 * mein icon-view ke saath rakhta hai. */
GtkWidget *computerview_create(AppWidgets *app);

/* populate_computer() ye teen functions call karta hai:
 *   begin -> (har device ke liye) add_disk -> end */
void computerview_begin(AppWidgets *app);
void computerview_add_disk(AppWidgets *app, const char *name, GIcon *icon,
                           const char *mount_path,
                           GVolume *volume_if_unmounted);
void computerview_end(AppWidgets *app);

/* TRUE: card page dikhao, FALSE: normal icon-view. */
void computerview_set_visible(AppWidgets *app, gboolean computer);

#endif /* COMPUTERVIEW_H */
