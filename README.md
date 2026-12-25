# Omastudy

Turns an exam's syllabus into a list for each day: theory, questions and reviews, in a study cycle that waits for you when you miss a day. It works without an exam date, and shows what fits once there is one.

![The day's list, with the timer beside it](screenshot.png)

![Progress: the streak, study days, syllabus seen and hours by week](screenshot-progress.png)

![Achievements: medals by group, faded until earned](screenshot-achievements.png)

- **The cycle.** Each subject gets turns by its weight in the exam and by how well you know it, from 0 to 5. Skipping a day never leaves a debt: the queue goes on from where it stopped.
- **Reviews.** What you get right and how well you remember it decide when a topic comes back (FSRS).
- **The timer.** Pomodoro or free. What you studied is saved as you go.
- **Mock exams.** Every other week before the notice is out, every week after it. The app says what to ask for in your question bank, scores the result by the exam's rules, and brings back sooner what went badly.
- **Essays.** Write on your own prompt or one Claude suggests. Claude marks it by aspect and quotes the mistakes; the app checks each quote and works out the mark by the syllabus's rule.
- **The notebook.** Keep the questions you got wrong, with your reasoning at the time. They come back in 2, 7 and 21 days, beside flashcards, and Claude can write cards and a summary of a topic starting from them. A review goes through all of it.
- **Foundation lessons.** Short tracks on the basics, a few each week beside the cycle, that topics can wait for.
- **Reminders.** Time to study, the end of each focus and, if you want, a nudge in the evening. The first and the last work with the app closed, through a systemd user timer.
- **The syllabus.** Import the PDF the exam published: Claude lists the roles, you pick yours, and each topic is checked against the document before the plan exists. Or paste a list, with `#` before each subject and one topic per line, or type it in.

Follows the Omarchy theme, text size and language, in English and Brazilian Portuguese.

## Shortcuts

| Key | Action |
| --- | --- |
| `1` to `7` | Today, Schedule, Syllabus, Progress, Notebook, Materials, Settings |
| `Space` | Start, pause or resume |
| `Enter` | Log the session, or open what is selected |
| `D` | Details of the task |
| `R` | Log without the timer |
| `A` / `T` / `X` | Postpone, swap or skip the task |
| `M` | In Schedule, see the whole week |
| `H` | Hours of the day |
| `Shift+←` / `Shift+→` | Pin a turn to another day |
| `F` | Pin, or let go of a pinned task |
| `Ctrl+R` | Plan today again |
| `+` / `-` | Your level in the subject or topic |
| `N` / `Shift+N` | New topic, new subject |
| `E` / `Del` | Edit, remove |
| `Shift+↑` / `Shift+↓` / `O` | In a subject, move a topic in the order to learn, suggest an order |
| `I` | Import a PDF: a new plan, or what changes in this one |
| `Ctrl+V` | Paste the syllabus |
| `C` | Plan settings |
| `B` | In Syllabus, foundation lessons |
| `S` | In Progress, log a mock exam |
| `D` | In Progress, essays |
| `B` | In a topic, its notebook |
| `N` / `Shift+N` / `G` / `V` | In the notebook, attach questions, new card, ask Claude, review |
| `/` | Find a topic |
| `P` | Plans |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo, redo |
| `?` | Every shortcut |
| `Q` | Pause, save and quit |

## On the bar

`plugin/` is a widget for the Omarchy bar: the time left in the focus, or today's progress. Click to open the app, right click to pause or resume.

```
mkdir -p ~/.config/omarchy/plugins/io.github.rlimapro.omastudy
cp -r plugin/{manifest.json,BarWidget.qml,Status.js,LICENSE,i18n} ~/.config/omarchy/plugins/io.github.rlimapro.omastudy/
omarchy bar put io.github.rlimapro.omastudy --section right
```

## Your data

One SQLite file in `~/.local/share/omastudy`, with a copy a day kept for two weeks beside it. Settings restores one. Nothing leaves the computer, except the text of a PDF you import and the essays and questions you choose to send: they go to Claude through your own [Claude Code](https://code.claude.com), after asking the first time, and count towards your plan's limit. Importing also needs `poppler`.

## Build

```sh
bin/build
bin/test
cmake --install build --prefix ~/.local
```

MIT licensed.
