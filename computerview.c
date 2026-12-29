#include "computerview.h"
#include "fileview_internal.h"

/* Card icons ka size app->icon_size (Ctrl+= / Ctrl+- zoom) follow karta hai;
 * card ki chaurai bhi usi ke hisab se badhti/ghatti hai. */
#define CV_PX_MIN 16
#define CV_PX_MAX 128

static int cv_px(AppWidgets *app) {
  return CLAMP(app->icon_size, CV_PX_MIN, CV_PX_MAX);
}

/* ---- CSS ---------------------------------------------------------------- */

static void cv_apply_css(void) {
  static gboolean applied = FALSE;
  if (applied)
    return;
  applied = TRUE;

  GtkCssProvider *provider = gtk_css_provider_new();
  const char *css =
      ".gtkfm-cv-page {"
      "  background-color: @theme_bg_color;"
      "}"
      ".gtkfm-cv-title {"
      "  font-size: 17px;"
      "  font-weight: 600;"
      "}"
      ".gtkfm-cv-card {"
      "  background-color: @theme_base_color;"
      "  border-radius: 14px;"
      "  border: 2px solid transparent;"
      "}"
      "flowboxchild.gtkfm-cv-child {"
      "  padding: 0;"
      "  background: transparent;"
      "  outline: none;"
      "}"
      "flowboxchild.gtkfm-cv-child:selected {"
      "  background: transparent;"
      "}"
      "flowboxchild.gtkfm-cv-child:hover .gtkfm-cv-card {"
      "  background-color: mix(@theme_base_color, @theme_selected_bg_color, "
      "0.10);"
      "}"
      "flowboxchild.gtkfm-cv-child:selected .gtkfm-cv-card {"
      "  border-color: alpha(@theme_selected_bg_color, 0.9);"
      "}"
      "flowboxchild.gtkfm-cv-child:focus .gtkfm-cv-card {"
      "  border-color: alpha(@theme_selected_bg_color, 0.6);"
      "}"
      ".gtkfm-cv-name {"
      "  font-size: 13px;"
      "}"
      ".gtkfm-cv-sub {"
      "  font-size: 11px;"
      "  opacity: 0.65;"
      "}"
      "progressbar.gtkfm-cv-bar trough {"
      "  min-height: 6px;"
      "  border-radius: 3px;"
      "  border: none;"
      "  background-color: alpha(@theme_fg_color, 0.12);"
      "}"
      "progressbar.gtkfm-cv-bar progress {"
      "  min-height: 6px;"
      "  border-radius: 3px;"
      "  border: none;"
      "  background-image: none;"
      "}"
      "progressbar.gtkfm-cv-bar-ok progress {"
      "  background-color: #2f7cf6;"
      "}"
      "progressbar.gtkfm-cv-bar-warn progress {"
      "  background-color: #f5a623;"
      "}"
      "progressbar.gtkfm-cv-bar-crit progress {"
      "  background-color: #e5484d;"
      "}";
  gtk_css_provider_load_from_data(provider, css, -1, NULL);
  gtk_style_context_add_provider_for_screen(
      gdk_screen_get_default(), GTK_STYLE_PROVIDER(provider),
      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref(provider);
}

static void cv_add_class(GtkWidget *w, const char *cls) {
  gtk_style_context_add_class(gtk_widget_get_style_context(w), cls);
}

/* ---- activation / context menu ------------------------------------------ */

static void cv_activate_child(AppWidgets *app, GtkWidget *child) {
  const char *path = g_object_get_data(G_OBJECT(child), "cv-path");
  GVolume *volume = g_object_get_data(G_OBJECT(child), "cv-volume");
  gboolean is_dir_card =
      GPOINTER_TO_INT(g_object_get_data(G_OBJECT(child), "cv-dir-card"));

  if (volume) {
    mount_computer_volume(app, volume);
    return;
  }
  if (path && *path) {
    open_path(app, path, TRUE);
    return;
  }
  if (!is_dir_card)
    set_status(app, "Is device ko direct browse nahi kiya ja sakta "
                    "(local path nahi mila)");
}

static void on_cv_child_activated(GtkFlowBox *box, GtkFlowBoxChild *child,
                                  gpointer user_data) {
  (void)box;
  cv_activate_child(user_data, GTK_WIDGET(child));
}

static void on_cv_dir_menu_open(GtkMenuItem *mi, gpointer user_data) {
  AppWidgets *app = user_data;
  const char *path = g_object_get_data(G_OBJECT(mi), "path");
  if (path && *path)
    open_path(app, path, TRUE);
}

static void cv_show_dir_menu(AppWidgets *app, const char *path,
                             GdkEventButton *event) {
  GtkWidget *menu = gtk_menu_new();
  GtkWidget *item = gtk_menu_item_new_with_label("Open");
  g_object_set_data_full(G_OBJECT(item), "path", g_strdup(path), g_free);
  g_signal_connect(item, "activate", G_CALLBACK(on_cv_dir_menu_open), app);
  gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
  gtk_widget_show_all(menu);
  gtk_menu_popup_at_pointer(GTK_MENU(menu), (GdkEvent *)event);
}

static gboolean on_cv_card_button_press(GtkWidget *eb, GdkEventButton *event,
                                        gpointer user_data) {
  AppWidgets *app = user_data;
  GtkWidget *child = g_object_get_data(G_OBJECT(eb), "cv-child");
  if (!child)
    return FALSE;

  GtkWidget *flow = gtk_widget_get_parent(child);
  if (flow && GTK_IS_FLOW_BOX(flow)) {
    gtk_flow_box_select_child(GTK_FLOW_BOX(flow), GTK_FLOW_BOX_CHILD(child));
    gtk_widget_grab_focus(child);
  }

  if (event->button == 1) {
    if (event->type == GDK_2BUTTON_PRESS)
      cv_activate_child(app, child);
    return TRUE;
  }

  if (event->button == 3 && event->type == GDK_BUTTON_PRESS) {
    const char *path = g_object_get_data(G_OBJECT(child), "cv-path");
    const char *name = g_object_get_data(G_OBJECT(child), "cv-name");
    GVolume *volume = g_object_get_data(G_OBJECT(child), "cv-volume");
    gboolean is_dir_card =
        GPOINTER_TO_INT(g_object_get_data(G_OBJECT(child), "cv-dir-card"));

    if (is_dir_card) {
      if (path && *path)
        cv_show_dir_menu(app, path, event);
    } else {
      show_computer_context_menu(app, path, name, volume == NULL,
                                 volume != NULL, volume, event);
    }
    return TRUE;
  }

  return FALSE;
}

/* ---- keyboard navigation ------------------------------------------------
 * GtkFlowBox ki apni arrow-key navigation edge par focus ko page se bahar
 * (sidebar / toolbar) bhej deti hai. Isliye arrows khud handle karte hain:
 * dono sections (My Directories + Disks) ek hi grid ki tarah, aur kinare par
 * pahunch kar focus wahin rukta hai. */

static GList *cv_all_children(AppWidgets *app) {
  GList *all = NULL;
  GtkWidget *flows[2] = {app->computer_dirs_flow, app->computer_disks_flow};
  for (int i = 0; i < 2; i++) {
    if (!flows[i])
      continue;
    GList *c = gtk_container_get_children(GTK_CONTAINER(flows[i]));
    all = g_list_concat(all, c);
  }
  return all;
}

static gboolean cv_child_geometry(GtkWidget *child, GtkWidget *page, gint *x,
                                  gint *y, gint *w, gint *h) {
  gint tx = 0, ty = 0;
  if (!gtk_widget_translate_coordinates(child, page, 0, 0, &tx, &ty))
    return FALSE;
  *x = tx;
  *y = ty;
  *w = gtk_widget_get_allocated_width(child);
  *h = gtk_widget_get_allocated_height(child);
  return TRUE;
}

static void cv_focus_child(AppWidgets *app, GtkWidget *target) {
  GtkWidget *flows[2] = {app->computer_dirs_flow, app->computer_disks_flow};
  for (int i = 0; i < 2; i++)
    if (flows[i])
      gtk_flow_box_unselect_all(GTK_FLOW_BOX(flows[i]));

  GtkWidget *flow = gtk_widget_get_parent(target);
  if (flow && GTK_IS_FLOW_BOX(flow))
    gtk_flow_box_select_child(GTK_FLOW_BOX(flow), GTK_FLOW_BOX_CHILD(target));
  gtk_widget_grab_focus(target);

  /* scroll karke dikhao */
  GtkWidget *page = gtk_widget_get_parent(app->computer_dirs_section);
  GtkWidget *sw = gtk_widget_get_ancestor(target, GTK_TYPE_SCROLLED_WINDOW);
  if (page && sw) {
    gint x, y, w, h;
    if (cv_child_geometry(target, page, &x, &y, &w, &h)) {
      GtkAdjustment *vadj =
          gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
      gtk_adjustment_clamp_page(vadj, y - 20, y + h + 20);
    }
  }
}

static gboolean on_cv_key_press(GtkWidget *widget, GdkEventKey *event,
                                gpointer user_data) {
  (void)widget;
  AppWidgets *app = user_data;
  guint key = event->keyval;
  if (event->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK))
    return FALSE;

  gboolean is_arrow = key == GDK_KEY_Left || key == GDK_KEY_Right ||
                      key == GDK_KEY_Up || key == GDK_KEY_Down ||
                      key == GDK_KEY_KP_Left || key == GDK_KEY_KP_Right ||
                      key == GDK_KEY_KP_Up || key == GDK_KEY_KP_Down;
  gboolean is_homeend = key == GDK_KEY_Home || key == GDK_KEY_End ||
                        key == GDK_KEY_KP_Home || key == GDK_KEY_KP_End;
  if (!is_arrow && !is_homeend)
    return FALSE;

  GList *all = cv_all_children(app);
  if (!all)
    return TRUE;

  GtkWidget *page = gtk_widget_get_parent(app->computer_dirs_section);
  GtkWidget *focus = gtk_window_get_focus(GTK_WINDOW(app->window));
  GtkWidget *cur = focus ? gtk_widget_get_ancestor(focus, GTK_TYPE_FLOW_BOX_CHILD)
                         : NULL;
  if (cur && !g_list_find(all, cur))
    cur = NULL;

  GtkWidget *target = NULL;

  if (is_homeend) {
    target = (key == GDK_KEY_Home || key == GDK_KEY_KP_Home)
                 ? all->data
                 : g_list_last(all)->data;
  } else if (!cur) {
    target = all->data;
  } else {
    gint cx, cy, cw, ch;
    if (page && cv_child_geometry(cur, page, &cx, &cy, &cw, &ch)) {
      gint ccx = cx + cw / 2, ccy = cy + ch / 2;
      gboolean left = key == GDK_KEY_Left || key == GDK_KEY_KP_Left;
      gboolean right = key == GDK_KEY_Right || key == GDK_KEY_KP_Right;
      gboolean up = key == GDK_KEY_Up || key == GDK_KEY_KP_Up;

      gint best_score = G_MAXINT;
      for (GList *l = all; l; l = l->next) {
        GtkWidget *c = l->data;
        if (c == cur || !gtk_widget_get_visible(c))
          continue;
        gint x, y, w, h;
        if (!cv_child_geometry(c, page, &x, &y, &w, &h))
          continue;
        gint mx = x + w / 2, my = y + h / 2;
        gint dx = mx - ccx, dy = my - ccy;
        gboolean same_row = ABS(dy) < MAX(ch, h) / 2;
        gint score;

        if (left || right) {
          if (!same_row || (left ? dx >= 0 : dx <= 0))
            continue;
          score = ABS(dx);
        } else {
          if (same_row || (up ? dy >= 0 : dy <= 0))
            continue;
          /* sab se qareeb wali row pehle, phir sab se qareeb column */
          score = ABS(dy) * 1000 + ABS(dx);
        }
        if (score < best_score) {
          best_score = score;
          target = c;
        }
      }
    }
    /* kuch nahi mila (kinara) -- focus wahin rehta hai */
    if (!target)
      target = cur;
  }

  if (target)
    cv_focus_child(app, target);
  g_list_free(all);
  return TRUE;
}

/* ---- card building ------------------------------------------------------ */

/* content ko card + event-box + FlowBoxChild mein lapet kar `flow` mein
 * daal deta hai. path/name/volume child par data ke tor par rakhe jate hain. */
static void cv_insert_card(AppWidgets *app, GtkWidget *flow, GtkWidget *content,
                           const char *path, const char *name, GVolume *volume,
                           gboolean is_dir_card) {
  GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  cv_add_class(card, "gtkfm-cv-card");
  gtk_container_add(GTK_CONTAINER(card), content);

  GtkWidget *eb = gtk_event_box_new();
  gtk_event_box_set_visible_window(GTK_EVENT_BOX(eb), FALSE);
  gtk_container_add(GTK_CONTAINER(eb), card);

  GtkWidget *child = gtk_flow_box_child_new();
  cv_add_class(child, "gtkfm-cv-child");
  gtk_container_add(GTK_CONTAINER(child), eb);

  g_object_set_data_full(G_OBJECT(child), "cv-path", g_strdup(path ? path : ""),
                         g_free);
  g_object_set_data_full(G_OBJECT(child), "cv-name", g_strdup(name ? name : ""),
                         g_free);
  if (volume)
    g_object_set_data_full(G_OBJECT(child), "cv-volume", g_object_ref(volume),
                           g_object_unref);
  g_object_set_data(G_OBJECT(child), "cv-dir-card",
                    GINT_TO_POINTER(is_dir_card));
  g_object_set_data(G_OBJECT(eb), "cv-child", child);

  g_signal_connect(eb, "button-press-event",
                   G_CALLBACK(on_cv_card_button_press), app);

  gtk_flow_box_insert(GTK_FLOW_BOX(flow), child, -1);
  gtk_widget_show_all(child);
}

static void cv_clear_flow(GtkWidget *flow) {
  if (!flow)
    return;
  GList *children = gtk_container_get_children(GTK_CONTAINER(flow));
  for (GList *l = children; l; l = l->next)
    gtk_widget_destroy(GTK_WIDGET(l->data));
  g_list_free(children);
}

static GtkWidget *cv_make_flow(AppWidgets *app) {
  GtkWidget *flow = gtk_flow_box_new();
  gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(flow), GTK_SELECTION_SINGLE);
  gtk_flow_box_set_activate_on_single_click(GTK_FLOW_BOX(flow), FALSE);
  gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(flow), TRUE);
  gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(flow), 1);
  gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(flow), 40);
  gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(flow), 14);
  gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(flow), 14);
  gtk_widget_set_halign(flow, GTK_ALIGN_START);
  gtk_widget_set_valign(flow, GTK_ALIGN_START);
  g_signal_connect(flow, "child-activated", G_CALLBACK(on_cv_child_activated),
                   app);
  g_signal_connect(flow, "key-press-event", G_CALLBACK(on_cv_key_press), app);
  return flow;
}

static GtkWidget *cv_make_title(const char *text) {
  GtkWidget *label = gtk_label_new(text);
  gtk_widget_set_halign(label, GTK_ALIGN_START);
  cv_add_class(label, "gtkfm-cv-title");
  return label;
}

static GtkWidget *cv_make_icon(GIcon *icon, const char *fallback, int px) {
  GtkWidget *image;
  if (icon)
    image = gtk_image_new_from_gicon(icon, GTK_ICON_SIZE_DIALOG);
  else
    image = gtk_image_new_from_icon_name(fallback, GTK_ICON_SIZE_DIALOG);
  gtk_image_set_pixel_size(GTK_IMAGE(image), px);
  return image;
}

/* ---- "My Directories" --------------------------------------------------- */

typedef struct {
  GUserDirectory dir;
  const char *label;
  const char *icons[4]; /* NULL-terminated fallback chain */
} CvDirDef;

// static const CvDirDef cv_dir_defs[] = {
//   {G_USER_DIRECTORY_DESKTOP,
//     "Desktop",
//     {"user-desktop", "folder-desktop", "folder", NULL}},
//
//     {G_USER_DIRECTORY_VIDEOS,
//       "Videos",
//       {"folder-videos", "folder-video", "folder", NULL}},
//
//       {G_USER_DIRECTORY_MUSIC,
//         "Music",
//         {"folder-music", "folder", NULL, NULL}},
//
//         {G_USER_DIRECTORY_PICTURES,
//           "Pictures",
//           {"folder-pictures", "folder", NULL, NULL}},
//
//           {G_USER_DIRECTORY_DOCUMENTS,
//             "Documents",
//             {"folder-documents", "folder", NULL, NULL}},
//
//             {G_USER_DIRECTORY_DOWNLOAD,
//               "Downloads",
//               {"folder-download", "folder-downloads", "folder", NULL}},
//
//               {G_USER_DIRECTORY_PUBLIC,
//                 "Public",
//                 {"folder-public", "folder", NULL, NULL}},
//
//                 {G_USER_DIRECTORY_TEMPLATES,
//                   "Templates",
//                   {"folder-templates", "folder", NULL, NULL}},
// };
static const CvDirDef cv_dir_defs[] = {
  {G_USER_DIRECTORY_DESKTOP,
    "Desktop",
    {"user-desktop", "folder-desktop", "folder", NULL}},

    {G_USER_DIRECTORY_VIDEOS,
      "Videos",
      {"folder-videos", "folder-video", "folder", NULL}},

      {G_USER_DIRECTORY_MUSIC,
        "Music",
        {"folder-music", "folder", NULL, NULL}},

        {G_USER_DIRECTORY_PICTURES,
          "Pictures",
          {"folder-pictures", "folder", NULL, NULL}},

          {G_USER_DIRECTORY_DOCUMENTS,
            "Documents",
            {"folder-documents", "folder", NULL, NULL}},

            {G_USER_DIRECTORY_DOWNLOAD,
              "Downloads",
              {"folder-download", "folder-downloads", "folder", NULL}},

              {G_USER_DIRECTORY_PUBLIC_SHARE,
                "Public",
                {"folder-public", "folder", NULL, NULL}},

                {G_USER_DIRECTORY_TEMPLATES,
                  "Templates",
                  {"folder-templates", "folder", NULL, NULL}},
};
// static const CvDirDef cv_dir_defs[] = {
//     {G_USER_DIRECTORY_DESKTOP,
//      "Desktop",
//      {"user-desktop", "folder-desktop", "folder", NULL}},
//     {G_USER_DIRECTORY_VIDEOS,
//      "Videos",
//      {"folder-videos", "folder-video", "folder", NULL}},
//     {G_USER_DIRECTORY_MUSIC,
//      "Music",
//      {"folder-music", "folder", NULL, NULL}},
//     {G_USER_DIRECTORY_PICTURES,
//      "Pictures",
//      {"folder-pictures", "folder", NULL, NULL}},
//     {G_USER_DIRECTORY_DOCUMENTS,
//      "Documents",
//      {"folder-documents", "folder", NULL, NULL}},
//     {G_USER_DIRECTORY_DOWNLOAD,
//      "Downloads",
//      {"folder-download", "folder-downloads", "folder", NULL}},
//      {G_USER_DIRECTORY_PUBLIC,
//        "Public",
//        {"folder-public", "folder-public", "folder", NULL}},
// };

static void cv_add_dir_cards(AppWidgets *app) {
  guint added = 0;
  for (guint i = 0; i < G_N_ELEMENTS(cv_dir_defs); i++) {
    const CvDirDef *d = &cv_dir_defs[i];
    const char *path = g_get_user_special_dir(d->dir);
    if (!path || !g_file_test(path, G_FILE_TEST_IS_DIR))
      continue;

    gint n = 0;
    while (d->icons[n])
      n++;
    GIcon *icon = g_themed_icon_new_from_names((char **)d->icons, n);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_top(box, 14);
    gtk_widget_set_margin_bottom(box, 12);
    gtk_widget_set_margin_start(box, 6);
    gtk_widget_set_margin_end(box, 6);
    gtk_widget_set_size_request(box, cv_px(app) + 32, -1);

    GtkWidget *image = cv_make_icon(icon, "folder", cv_px(app));
    gtk_box_pack_start(GTK_BOX(box), image, FALSE, FALSE, 0);

    GtkWidget *label = gtk_label_new(d->label);
    gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(label), 12);
    cv_add_class(label, "gtkfm-cv-name");
    gtk_box_pack_start(GTK_BOX(box), label, FALSE, FALSE, 0);

    cv_insert_card(app, app->computer_dirs_flow, box, path, d->label, NULL,
                   TRUE);
    g_object_unref(icon);
    added++;
  }

  if (app->computer_dirs_section)
    gtk_widget_set_visible(app->computer_dirs_section, added > 0);
}

/* ---- "Disks" ------------------------------------------------------------ */

static gboolean cv_query_usage(const char *path, guint64 *total,
                               guint64 *used) {
  if (!path || !*path)
    return FALSE;
  /* gvfs/MTP fuse mounts par statfs dheema ya bekar hota hai */
  if (strstr(path, "/gvfs/") || strstr(path, "/.gvfs"))
    return FALSE;

  GFile *f = g_file_new_for_path(path);
  GFileInfo *info = g_file_query_filesystem_info(
      f, G_FILE_ATTRIBUTE_FILESYSTEM_SIZE "," G_FILE_ATTRIBUTE_FILESYSTEM_FREE,
      NULL, NULL);
  g_object_unref(f);
  if (!info)
    return FALSE;

  guint64 size =
      g_file_info_get_attribute_uint64(info, G_FILE_ATTRIBUTE_FILESYSTEM_SIZE);
  guint64 free_b =
      g_file_info_get_attribute_uint64(info, G_FILE_ATTRIBUTE_FILESYSTEM_FREE);
  g_object_unref(info);

  if (size == 0)
    return FALSE;
  *total = size;
  *used = size > free_b ? size - free_b : 0;
  return TRUE;
}

void computerview_add_disk(AppWidgets *app, const char *name, GIcon *icon,
                           const char *mount_path,
                           GVolume *volume_if_unmounted) {
  if (!app->computer_disks_flow)
    return;

  GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
  gtk_widget_set_margin_top(hbox, 12);
  gtk_widget_set_margin_bottom(hbox, 12);
  gtk_widget_set_margin_start(hbox, 12);
  gtk_widget_set_margin_end(hbox, 14);
  gtk_widget_set_size_request(hbox, cv_px(app) + 174, -1);

  GtkWidget *image = cv_make_icon(icon, "drive-harddisk", cv_px(app));
  gtk_widget_set_valign(image, GTK_ALIGN_CENTER);
  gtk_box_pack_start(GTK_BOX(hbox), image, FALSE, FALSE, 0);

  GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
  gtk_widget_set_valign(vbox, GTK_ALIGN_CENTER);
  gtk_box_pack_start(GTK_BOX(hbox), vbox, TRUE, TRUE, 0);

  GtkWidget *name_label = gtk_label_new(name);
  gtk_widget_set_halign(name_label, GTK_ALIGN_START);
  gtk_label_set_xalign(GTK_LABEL(name_label), 0.0);
  gtk_label_set_ellipsize(GTK_LABEL(name_label), PANGO_ELLIPSIZE_END);
  gtk_label_set_max_width_chars(GTK_LABEL(name_label), 20);
  cv_add_class(name_label, "gtkfm-cv-name");
  gtk_box_pack_start(GTK_BOX(vbox), name_label, FALSE, FALSE, 0);

  guint64 total = 0, used = 0;
  gboolean have_usage =
      !volume_if_unmounted && cv_query_usage(mount_path, &total, &used);

  if (have_usage) {
    gdouble fraction = (gdouble)used / (gdouble)total;
    GtkWidget *bar = gtk_progress_bar_new();
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(bar), fraction);
    cv_add_class(bar, "gtkfm-cv-bar");
    cv_add_class(bar, fraction >= 0.90   ? "gtkfm-cv-bar-crit"
                      : fraction >= 0.70 ? "gtkfm-cv-bar-warn"
                                         : "gtkfm-cv-bar-ok");
    gtk_box_pack_start(GTK_BOX(vbox), bar, FALSE, FALSE, 0);

    char *used_s = g_format_size(used);
    char *total_s = g_format_size(total);
    char *txt = g_strdup_printf("%s/%s", used_s, total_s);
    GtkWidget *sub = gtk_label_new(txt);
    gtk_widget_set_halign(sub, GTK_ALIGN_START);
    gtk_label_set_xalign(GTK_LABEL(sub), 0.0);
    cv_add_class(sub, "gtkfm-cv-sub");
    gtk_box_pack_start(GTK_BOX(vbox), sub, FALSE, FALSE, 0);
    g_free(txt);
    g_free(total_s);
    g_free(used_s);
  } else if (volume_if_unmounted) {
    GtkWidget *sub = gtk_label_new("Not mounted");
    gtk_widget_set_halign(sub, GTK_ALIGN_START);
    gtk_label_set_xalign(GTK_LABEL(sub), 0.0);
    cv_add_class(sub, "gtkfm-cv-sub");
    gtk_box_pack_start(GTK_BOX(vbox), sub, FALSE, FALSE, 0);
  }

  cv_insert_card(app, app->computer_disks_flow, hbox, mount_path, name,
                 volume_if_unmounted, FALSE);
}

/* ---- public API --------------------------------------------------------- */

GtkWidget *computerview_create(AppWidgets *app) {
  cv_apply_css();

  GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  cv_add_class(page, "gtkfm-cv-page");
  gtk_widget_set_margin_top(page, 20);
  gtk_widget_set_margin_bottom(page, 20);
  gtk_widget_set_margin_start(page, 20);
  gtk_widget_set_margin_end(page, 20);

  /* My Directories */
  GtkWidget *dirs_section = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_box_pack_start(GTK_BOX(dirs_section), cv_make_title("My Directories"),
                     FALSE, FALSE, 0);
  app->computer_dirs_flow = cv_make_flow(app);
  gtk_box_pack_start(GTK_BOX(dirs_section), app->computer_dirs_flow, FALSE,
                     FALSE, 0);
  app->computer_dirs_section = dirs_section;
  gtk_box_pack_start(GTK_BOX(page), dirs_section, FALSE, FALSE, 0);

  /* Disks */
  GtkWidget *disks_section = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_widget_set_margin_top(disks_section, 14);
  gtk_box_pack_start(GTK_BOX(disks_section), cv_make_title("Disks"), FALSE,
                     FALSE, 0);
  app->computer_disks_flow = cv_make_flow(app);
  gtk_box_pack_start(GTK_BOX(disks_section), app->computer_disks_flow, FALSE,
                     FALSE, 0);
  gtk_box_pack_start(GTK_BOX(page), disks_section, FALSE, FALSE, 0);

  GtkWidget *scrolled = gtk_scrolled_window_new(NULL, NULL);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled),
                                 GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_container_add(GTK_CONTAINER(scrolled), page);
  gtk_widget_show_all(scrolled);
  return scrolled;
}

void computerview_begin(AppWidgets *app) {
  /* Auto-refresh par cards dobara bante hain -- agar focus kisi card par tha
   * to uska index yaad rakho taake end() wahin wapas focus de sake. */
  int restore_idx = 0;
  GtkWidget *focus =
      app->window ? gtk_window_get_focus(GTK_WINDOW(app->window)) : NULL;
  GtkWidget *cur =
      focus ? gtk_widget_get_ancestor(focus, GTK_TYPE_FLOW_BOX_CHILD) : NULL;
  if (cur) {
    GList *all = cv_all_children(app);
    int idx = g_list_index(all, cur);
    if (idx >= 0)
      restore_idx = idx + 1;
    g_list_free(all);
  }
  if (app->view_stack)
    g_object_set_data(G_OBJECT(app->view_stack), "cv-restore-idx",
                      GINT_TO_POINTER(restore_idx));

  cv_clear_flow(app->computer_dirs_flow);
  cv_clear_flow(app->computer_disks_flow);
  cv_add_dir_cards(app);
}

void computerview_end(AppWidgets *app) {
  if (!app->computer_disks_flow || !app->window)
    return;

  GtkWidget *cur_focus = gtk_window_get_focus(GTK_WINDOW(app->window));
  if (cur_focus == app->path_entry || cur_focus == app->search_entry)
    return;

  gboolean fresh = GPOINTER_TO_INT(
      g_object_get_data(G_OBJECT(app->view_stack), "cv-fresh"));
  int restore_idx = GPOINTER_TO_INT(
      g_object_get_data(G_OBJECT(app->view_stack), "cv-restore-idx"));
  g_object_set_data(G_OBJECT(app->view_stack), "cv-fresh", GINT_TO_POINTER(0));
  g_object_set_data(G_OBJECT(app->view_stack), "cv-restore-idx",
                    GINT_TO_POINTER(0));

  GtkWidget *target = NULL;
  if (restore_idx > 0) {
    GList *all = cv_all_children(app);
    GList *n = g_list_nth(all, restore_idx - 1);
    if (n)
      target = n->data;
    g_list_free(all);
  } else if (fresh) {
    target = GTK_WIDGET(gtk_flow_box_get_child_at_index(
        GTK_FLOW_BOX(app->computer_disks_flow), 0));
  }
  /* refresh ke waqt agar focus card par nahi tha to focus kahin nahi churate */
  if (target && gtk_widget_get_visible(target))
    cv_focus_child(app, target);
}

void computerview_set_visible(AppWidgets *app, gboolean computer) {
  if (!app->view_stack)
    return;
  /* "fresh" = abhi-abhi Computer par aaye (refresh nahi) */
  gboolean was_active = GPOINTER_TO_INT(
      g_object_get_data(G_OBJECT(app->view_stack), "cv-active"));
  g_object_set_data(G_OBJECT(app->view_stack), "cv-active",
                    GINT_TO_POINTER(computer));
  g_object_set_data(G_OBJECT(app->view_stack), "cv-fresh",
                    GINT_TO_POINTER(computer && !was_active));
  gtk_stack_set_visible_child_name(GTK_STACK(app->view_stack),
                                   computer ? "computer" : "files");
}
