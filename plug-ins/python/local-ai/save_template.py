#   This program is free software: you can redistribute it and/or modify
#   it under the terms of the GNU General Public License as published by
#   the Free Software Foundation; either version 3 of the License, or
#   (at your option) any later version.
#
#   This program is distributed in the hope that it will be useful,
#   but WITHOUT ANY WARRANTY; without even the implied warranty of
#   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#   GNU General Public License for more details.
#
#   You should have received a copy of the GNU General Public License
#   along with this program.  If not, see <https://www.gnu.org/licenses/>.

"""The window "Save as a Template": keeps the design under "My templates", or exports it for the creator of GIMPCraft.

exports: create_procedure
used_by: local-ai.py. image_save_as_template_cmd_callback() of app/actions/image-commands.c opens it
related: ready_designs.py saves and exports, template_package.py is the format of the file,
         design-templates/add-template.py is what the creator does with it
rules:   nothing is sent from here: the person gets a file, and sends it themselves
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | photo to template | created
"""

import os

import gi
gi.require_version('Gimp', '3.0')
from gi.repository import Gimp, Gio, GLib

import ready_designs
import template_package
import window_parts

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-save-template'
ADDRESS = 'https://github.com/laur23212/GIMPCraft/issues/new'
MOST = 25e6             # bytes, GitHub takes no larger files


class Window(window_parts.Parts):
    def __init__(self, image):
        super().__init__(PROC_NAME)
        Gtk = self.Gtk
        self.image, self.path = image, None
        self.window = self._new_window(_("Save as a Template"), PROC_NAME, 620, 420)
        whole = self._box(spacing=12, margin=18)
        self.window.add(whole)
        line = self._box(False, 18)
        whole.pack_start(line, False, False, 0)
        line.pack_start(Gtk.Image(pixbuf=self._preview(), valign=Gtk.Align.START), False, False, 0)
        form = self._box(spacing=6)
        line.pack_start(form, True, True, 0)

        form.pack_start(self._label(_("Name of the template")), False, False, 0)
        self.name = Gtk.Entry(text=self._first_name(), activates_default=True)
        self.name.connect('changed', lambda _entry: self._changed())
        form.pack_start(self.name, False, False, 0)
        form.pack_start(self._label(_("Category"), margin_top=6), False, False, 0)
        self.category = Gtk.ComboBoxText()
        self.category.append('', _("Only \"My templates\""))
        for name, title in ready_designs.categories():
            self.category.append(name, _(title))
        self.category.set_active_id(self._first_category())
        form.pack_start(self.category, False, False, 0)
        self.save = self._button(_("_Save to My Templates"), self._save, True, margin_top=6, halign=Gtk.Align.START)
        form.pack_start(self.save, False, False, 0)
        self.said = self._label('')
        self.said.set_no_show_all(True)
        form.pack_start(self.said, False, False, 0)

        whole.pack_start(Gtk.Separator(margin_top=6), False, False, 0)
        whole.pack_start(self._label(_("Export for the creator"), 'create-title'), False, False, 0)
        whole.pack_start(self._label(_("Should everybody have this template? Export it and send the file to the creator of "
                                       "GIMPCraft, so that he can integrate it in future versions.")), False, False, 0)
        whole.pack_start(self._label(_("Only send what you made yourself, with pictures that everybody may use. All layers "
                                       "are in the file, also the hidden ones."), 'create-dim'), False, False, 0)
        line = self._box(False, 8)
        line.pack_start(self._button(_("_Export for the Creator…"), self._export), False, False, 0)
        whole.pack_start(line, False, False, 0)

        self.sent = self._box(spacing=8)
        self.where = self._label('')
        self.where.set_selectable(True)
        self.sent.pack_start(self.where, False, False, 0)
        line = self._box(False, 8)
        line.pack_start(self._button(_("Show the _File"), self._show_file), False, False, 0)
        line.pack_start(self._button(_("Open the _Page to Send It"), self._open_page), False, False, 0)
        self.sent.pack_start(line, False, False, 0)
        self.sent.show_all()
        self.sent.set_no_show_all(True)
        self.sent.hide()
        whole.pack_start(self.sent, False, False, 0)

        line = self._box(False, 8)
        line.pack_end(self._button(_("_Close"), self.window.close), False, False, 0)
        whole.pack_end(line, False, False, 0)
        self._changed()
        whole.show_all()
        self.window.show()

    def _preview(self):
        width, height = self.image.get_width(), self.image.get_height()
        scale = min(1, 200 / max(width, height))
        return self.image.get_thumbnail(max(1, round(width * scale)), max(1, round(height * scale)),
                                        Gimp.PixbufTransparency.SMALL_CHECKS)

    def _first_name(self):
        file = self.image.get_file()
        if file:
            return template_package.clean_name(os.path.splitext(file.get_basename())[0])
        named = self.image.get_parasite('gimpcraft-name')       # photo-template-dialog.c writes it
        if named:
            return template_package.clean_name(bytes(named.get_data()).rstrip(b'\0').decode('utf-8', 'replace'))
        return _("My template")

    def _first_category(self):
        """The one that it had the last time"""
        return template_package.read_note(ready_designs.own_path(self.name.get_text())).get('category', '')

    def _changed(self):
        name = self.name.get_text().strip()
        self.save.set_sensitive(bool(name))
        there = bool(name) and os.path.exists(ready_designs.own_path(name))
        self.save.set_label(_("_Replace the Template") if there else _("_Save to My Templates"))
        self._say(_("You already have a template with this name.") if there else '')

    def _say(self, text):
        self.said.set_text(text)
        self.said.set_visible(bool(text))

    def _save(self):
        try:
            ready_designs.save_own(self.image, self.name.get_text(), self.category.get_active_id() or '')
        except (GLib.Error, OSError) as error:
            self._say(str(error))
            return
        self._changed()
        self._say(_("Saved. You find it in Templates, under \"My templates\"."))

    # ---- For the creator ----------------------------------------------------

    def _export(self):
        Gtk = self.Gtk
        name = template_package.clean_name(self.name.get_text())
        dialog = Gtk.FileChooserNative.new(_("Export for the Creator of GIMPCraft"), self.window,
                                           Gtk.FileChooserAction.SAVE, None, None)
        dialog.set_do_overwrite_confirmation(True)
        dialog.set_current_name(name + template_package.ENDING)
        folder = (GLib.get_user_special_dir(GLib.UserDirectory.DIRECTORY_DESKTOP) or GLib.get_home_dir())
        if folder:
            dialog.set_current_folder(folder)
        path = dialog.get_filename() if dialog.run() == Gtk.ResponseType.ACCEPT else None
        dialog.destroy()
        if not path:
            return
        if not path.endswith('.zip'):
            path += template_package.ENDING
        try:
            ready_designs.export(self.image, name, self.category.get_active_id() or '', path)
        except (GLib.Error, OSError) as error:
            self.where.set_text(str(error))
            self.sent.show()
            return
        self.path = path
        text = _("Exported: %s\n\nSend this file to the creator of GIMPCraft, so that he can integrate the template in "
                 "future GIMPCraft versions. On the page, sign in to GitHub and drag the file into the message. "
                 "Everybody can see it there.") % path
        if os.path.getsize(path) > MOST:
            text += '\n\n' + _("It is larger than 25 MB, which is too much for the page. Put it in an online storage, and "
                               "send the link.")
        self.where.set_text(text)
        self.sent.show()

    def _open(self, address):
        try:
            window_parts.open_address(address)
        except GLib.Error as error:
            self.where.set_text(error.message)

    def _show_file(self):
        self._open(Gio.File.new_for_path(os.path.dirname(self.path)).get_uri())

    def _open_page(self):
        self._open(ADDRESS + '?title=' + GLib.uri_escape_string('Template for GIMPCraft', None, False))


def _run(procedure, run_mode, image, _drawables, _config, _data):
    if run_mode != Gimp.RunMode.INTERACTIVE:
        return procedure.new_return_values(Gimp.PDBStatusType.CALLING_ERROR,
                                           GLib.Error('This procedure only works interactively.'))
    window = Window(image)
    window.Gtk.main()
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


def create_procedure(plug_in):
    procedure = Gimp.ImageProcedure.new(plug_in, PROC_NAME, Gimp.PDBProcType.PLUGIN, _run, None)
    mask = Gimp.ProcedureSensitivityMask
    procedure.set_sensitivity_mask(mask.DRAWABLE | mask.DRAWABLES | mask.NO_DRAWABLES)
    procedure.set_documentation(_("Keep this design as a template, or export it for the creator of GIMPCraft"),
                                _("File > Save as a Template opens it."), PROC_NAME)
    procedure.set_menu_label(_("Save as a _Template..."))
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2027')
    return procedure
