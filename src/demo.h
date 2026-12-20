#pragma once

#include "agent.h"

#include <QString>

class Backend;
class FixedClock;
class Essays;
class Importer;
class Library;
class Notebook;

// Made-up study history, for screenshots and for looking at the screens
// without touching anybody's data.
// Answers from files, <folder>/overview.json and <folder>/syllabus.json, in
// place of the real one.
class ScriptedAgent : public Agent {
public:
    explicit ScriptedAgent(const QString &folder) : m_folder(folder) {}
    void ask(const Request &request) override;
    void cancel() override { ++m_turn; }
    QList<Request> asked;
    QString trouble;  // fails with this code instead

private:
    QString m_folder;
    int m_turn = 0;
};

// Takes the import of <folder>/edital.pdf or .txt up to the role, or with
// `check` to the draft.
void fillDemoImport(Importer &importer, const QString &folder, bool check);

// Two prompts, one written and marked.
void fillDemoLibrary(Library &library, Backend &backend);
void fillDemoNotebook(Notebook &notebook, Backend &backend);
void fillDemoEssays(Essays &essays, Backend &backend);

void fillDemo(Backend &backend, FixedClock &clock, const char *scene);
