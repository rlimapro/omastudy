#pragma once

#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

// What a course's PDF is made of, read from its own table of contents, the
// way the user would look it up: the titles, and the page each one really
// starts on. The printed page numbers are only a hint, since a course counts
// its pages its own way; the page is where the title is found in the text.
// The rules are in docs/omastudy-painel/materiais.md (M3 to M6).
namespace outline {

struct Section {
    QString title;
    int page = 0, pageEnd = 0;  // 0 when it couldn't be told
    QString kind;               // theory, questions or summary
};

// What a file is, from its name: book, slides, summary, map, questions or
// other; and which copy of a book, when the course gives several.
QString kindOf(const QString &fileName);
QString variantOf(const QString &fileName);  // "", "grifada" or "simplificada"
// The book that a copy of it belongs to, by name: "Aula 05_Apostila".
QString baseOf(const QString &fileName);
QString kindOfSection(const QString &title);

// The pages as pdftotext writes them, laid out and plain, form feeds apart.
// Of the laid out text only the first pages are needed.
QList<Section> read(const QStringList &layoutPages, const QStringList &plainPages);
// A part that ends where it starts, with the next one on its page, is the
// heading over what follows ("Código de Ética", then "1.1 Código de Ética -
// Teoria"): the first part of a file spans its theory, any other the part
// under it. Without this, the chapter is linked as its one first page.
void spanHeadings(QList<Section> &parts);
// A name for a file that has no table of contents: its own name, when that
// says something, or else the first lines of its first page.
QString titleOf(const QString &fileName, const QString &firstPage);
// The name of the chapter, as it heads its contents ("PADRÕES GRASP" over
// "Sumário"), or "".
QString chapterOf(const QStringList &layoutPages);
// Whether the name of a file only says where it is in its course.
bool bareName(const QString &fileName);

// What a part teaches beyond its title (M21): the technical terms in it
// (with two capitals or more: SAML, OAuth, GraphQL) and the short lines alone
// that head its subparts, each with the first page it is on. A part's title
// rarely names all it covers: "Autenticação e Seus Mecanismos" holds SAML.
struct Term {
    QString text, key;  // as written; and what is compared, "#" ahead of a heading
    int page = 0, count = 0;
    bool heading = false;
};
// The lines that repeat over the pages: the course's headers and footers.
QSet<QString> repeatedLines(const QStringList &plainPages);
// The terms of the pages from to to, counted from 1, most used first; the
// headings after them, in their order.
QList<Term> termsOf(const QStringList &plainPages, int from, int to, const QSet<QString> &repeated);
// The words of a name that terms are looked up by: "Single Sign-On (SSO) e
// SAML" gives sso and saml; a name in brackets, whole ("by design"); and the
// name itself, for the headings.
QStringList keysOf(const QString &name);

// Lower case, no accents, letters and digits only: what is compared.
QString folded(const QString &text);

// What a linked part says about a topic, for Claude to judge whether it
// teaches it: how many times each of the topic's words is in the pages,
// the opening of the part, and the passages around the words, best first
// and then in their order, each under its page. Short enough to send.
struct Evidence {
    QString text;         // the opening and the passages, "[p. 81] ..."
    QStringList counts;   // "saml 4", for each word looked for
    int hits = 0;
};
Evidence evidenceOf(const QStringList &pages, int firstPage, const QString &topic, int budget = 4500);

} // namespace outline
