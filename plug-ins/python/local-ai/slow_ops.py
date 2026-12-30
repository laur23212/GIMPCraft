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
"""What the assistant can do that takes long: a background from the internet, and what an AI draws.

exports: TOOLS, SLOW, run
used_by: local-ai.py
related: gimp_ops.py — all that is done at once
rules:   runs on the worker thread of the chat, so that its window stays alive. GIMP is only called with on_main.
         Only the search words go to the internet, never the picture. Nothing is downloaded that the person has not
         chosen before, except the background picture they ask for.
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | ask qwen | created
"""

import random

import ai_fill
import ai_smile
import design_builder
import design_jobs
import fill_engine
import gimp_ops
import photo_sources
from gi.repository import Gimp, GLib

def _(message): return GLib.dgettext(None, message)

NOT_INSTALLED = ('The AI that draws is not installed. Say that it can be added in Edit > Optional Features '
                 '(AI Fill and AI Reimagine, %.1f GB). Everything else was not affected.')


class Work:
    """What a slow tool needs from the chat."""

    def __init__(self, on_main, status, cancelled, free_memory):
        self.on_main = on_main              # runs a function on the main thread and returns its result
        self.status = status                # shows what it is doing
        self.cancelled = cancelled
        self.free_memory = free_memory      # ends the language model, both do not fit on most graphics cards
        self.filler = None                  # for "Stop"

    def draw(self, make_job, generate, finish):
        """The three steps of ai_fill.Job"""
        job = self.on_main(make_job)
        try:
            self.free_memory()
            self.filler = fill_engine.Filler(ai_fill.own_dir())
            text = _("The AI is drawing...")

            def progress(part):
                if part:
                    self.status('%s %d%%' % (text, round(100 * part)))
            self.status(text)
            results = generate(job, self.filler, progress)
            return self.on_main(finish, job, results)
        finally:
            self.filler = None
            job.close()


def _need(model):
    _names, size = fill_engine.missing(ai_fill.own_dir(), model)
    if size:
        raise gimp_ops.OpError(NOT_INSTALLED % size)


def slow_new_background(image, params, work):
    words = str(params.get('search_words') or '').strip()
    if not words:
        raise gimp_ops.OpError('"search_words" is required, like "tropical beach"')
    number = round(gimp_ops.number(params, 'number', 1, 12, 1))
    work.status(_("Looking for pictures…"))
    folder = design_jobs.cache()
    try:
        found = photo_sources.search(words, 'photo', 12, folder, design_jobs.picture_keys(), 'en', museums=False)
        wide = image_is_wide(work, image)
        found.sort(key=lambda picture: picture.shape != 'unknown' and (picture.shape == 'tall') == wide)
        if len(found) < number:
            raise gimp_ops.OpError('There are only %d pictures for these words. Try one or two simple English words.'
                                   % len(found))
        picture = found[number - 1]
        path = photo_sources.fetch(picture, folder, 'url')
    except photo_sources.SourceError as error:
        raise gimp_ops.OpError('The free picture websites do not answer (%s). Say that the internet is needed for '
                               'this.' % error)
    work.status(_("Changing the background..."))
    title = picture.get('title', '')[:60]

    def put():
        pixbuf = design_builder.load_picture(path)
        layer = Gimp.Layer.new_from_pixbuf(image, title or _("Background"), pixbuf, 100, Gimp.LayerMode.NORMAL, 0, 0)
        gimp_ops.call('gimp-assistant-background', image=image, picture=layer)
        Gimp.displays_flush()
    work.on_main(put)
    return {'ok': True, 'picture': title, 'number': number, 'how_many_there_are': len(found),
            'note': 'If they do not like it, use the next number.'}


def image_is_wide(work, image):
    return work.on_main(lambda: image.get_width() >= image.get_height())


def slow_smile_with_teeth(image, params, work):
    who = gimp_ops.choice(params, 'who', ('person', 'animal'))
    how = gimp_ops.choice(params, 'how', ('small', 'big'), 'big')
    _need(ai_smile.MODEL)
    box = work.on_main(gimp_ops.box_of, image, params, False)
    if box:
        areas = [box]
    elif who == 'person':
        areas = work.on_main(gimp_ops.faces, image)
        if not areas:
            raise gimp_ops.OpError('No face was found. Give a box around it.')
    else:
        raise gimp_ops.OpError('Give a box around the face of the animal.')
    for area in areas:
        work.draw(lambda: ai_smile.Job(image, area),
                  lambda job, filler, progress: job.generate(filler, who, how, random.randrange(2 ** 31), progress),
                  lambda job, results: job.finish(results[0], who == 'person') and None)
        if work.cancelled():
            break


def slow_draw_with_ai(image, params, work):
    prompt = str(params.get('what') or '').strip()
    if not prompt:
        raise gimp_ops.OpError('"what" is required')
    model = fill_engine.pick_model(ai_fill.own_dir())
    _need(model)
    if not work.on_main(lambda: Gimp.Selection.bounds(image)[1]):
        raise gimp_ops.OpError('Select the place first.')
    work.draw(lambda: ai_fill.Job(image, model),
              lambda job, filler, progress: job.generate(filler, prompt, 1, random.randrange(2 ** 31), progress),
              lambda job, results: job.finish(results, prompt) and None)


TOOLS = [
    gimp_ops.tool('new_background', 'Put a free photo from the internet behind the person or thing in front. It is cut '
                  'out by itself, and gets the light of the new background.', ['search_words'],
                  search_words={'type': 'string', 'description': 'one to three English words, like "tropical beach"'},
                  number={'type': 'integer', 'description': '1 is the best picture, 2 the next one'}),
    gimp_ops.tool('smile_with_teeth', 'An AI draws a smile with teeth on a person or an animal. Takes long. For a person '
                  'who should smile a little without it, use edit_photo with "smile".', ['who'],
                  who=gimp_ops.enum('person', 'animal'), how=gimp_ops.enum('small', 'big'), **gimp_ops.BOX),
    gimp_ops.tool('draw_with_ai', 'An AI draws something new where the selection is. Takes long. Only if no other tool can '
                  'do it.', ['what'], what={'type': 'string', 'description': 'what should be there, in English'}),
]

SLOW = {tool['function']['name']: globals()['slow_' + tool['function']['name']] for tool in TOOLS}


def run(image, name, params, work):
    """Like gimp_ops.run(), but on the worker thread."""
    if not isinstance(params, dict):
        return False, {'error': 'The arguments must be a JSON object'}
    try:
        return True, SLOW[name](image, params, work) or {'ok': True}
    except gimp_ops.OpError as error:
        return False, {'error': str(error)}
