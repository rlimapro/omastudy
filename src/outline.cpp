#include "outline.h"

#include <QHash>
#include <QRegularExpression>
#include <algorithm>
#include <optional>

namespace outline {

namespace {

const QRegularExpression &leader() {
    static const QRegularExpression re(R"((\.\s?){3,}|…{2,}|-{4,}|_{4,})");
    return re;
}

// Lines a page repeats at the top or bottom, and the course's watermarks.
bool noise(const QString &line) {
    static const QRegularExpression re(R"(t\.me/|www\.|https?://|^\s*@\w|dicas e agenda|agora em [aá]udio|\b\d+\s*/\s*\d+\s*$|^\s*\d+\s*$)", QRegularExpression::CaseInsensitiveOption);
    return re.match(line).hasMatch() && !leader().match(line).hasMatch();
}

bool heading(const QString &line) {
    static const QRegularExpression re(R"(^\s*(índice|indice|sumário|sumario|conteúdo)\s*$)", QRegularExpression::CaseInsensitiveOption);
    return re.match(line).hasMatch();
}

struct Entry {
    QString title;
    int page = 0;
};

// One line of a table of contents, or nothing. Numbers in front ("6.2.1",
// "3)") go: the title is what the text repeats.
std::optional<Entry> entry(QString line, bool numberedOnly, int pages) {
    // Under its heading, a contents may set the page far to the right, past
    // a wide gap, with no dots.
    static const QRegularExpression gap(R"(\S\s{6,}\d{1,4}\s*$)");
    const bool spaced = numberedOnly && gap.match(line).hasMatch();
    line = line.simplified();
    const bool led = leader().match(line).hasMatch() || spaced;
    static const QRegularExpression numbered(R"(^(\d+(\.\d+)*[.)]?|[IVX]+[.)])\s+)");
    const bool hasNumber = numbered.match(line).hasMatch();
    if (!led && !(numberedOnly && hasNumber))
        return {};
    line.remove(numbered);
    Entry out;
    static const QRegularExpression tail(R"(\s*((\.\s?){3,}|…{2,}|-{4,}|_{4,})?\s*(\d{1,4})?\s*$)");
    const auto end = tail.match(line);
    if (end.hasMatch()) {
        const int page = end.captured(3).toInt();
        // "ISO 27001" keeps its number: a page can't be past the end.
        if (end.captured(3).isEmpty() || (page > 0 && page <= pages) || end.captured(1).size())
            line = line.left(end.capturedStart());
        if (page > 0 && page <= pages)
            out.page = page;
    }
    line.remove(leader());
    out.title = line.simplified();
    static const QRegularExpression letters(R"(\p{L}.*\p{L}.*\p{L})");
    // "POP3) - Cebraspe" is the end of a title the layout broke in two.
    const int close = out.title.indexOf(')'), open = out.title.indexOf('(');
    if (!letters.match(out.title).hasMatch() || out.title.startsWith('-') || out.title.size() > 160 || (close >= 0 && (open < 0 || open > close)))
        return {};
    return out;
}

// A page where the title heads a line comes first; a page that only
// mentions it, after.
int find(const QStringList &folded, const QList<QStringList> &lines, const QString &title, int from) {
    // The text heads a part with its name alone: "HTTP", for "HTTP - Teoria".
    static const QRegularExpression part(R"(\s*[-–]\s*(teoria|resumo|mapa mental)\s*$)", QRegularExpression::CaseInsensitiveOption);
    QString needle = outline::folded(QString(title).remove(part)).left(48);
    if (needle.size() < 5)
        return 0;
    for (int p = std::max(0, from); p < lines.size(); ++p)
        for (int i = 0; i < lines[p].size(); ++i)
            if ((lines[p][i] + lines[p].value(i + 1)).startsWith(needle))  // a heading may take two lines
                return p + 1;
    for (int p = std::max(0, from); p < folded.size(); ++p)
        if (folded[p].contains(needle))
            return p + 1;
    return 0;
}

bool mentions(const QString &page, const QString &title) {
    static const QRegularExpression part(R"(\s*[-–]\s*(teoria|resumo|mapa mental)\s*$)", QRegularExpression::CaseInsensitiveOption);
    const QString needle = outline::folded(QString(title).remove(part)).left(48);
    return needle.size() >= 5 && page.contains(needle);
}

} // namespace

QString folded(const QString &text) {
    QString out;
    for (const QChar c : text.normalized(QString::NormalizationForm_D))
        if (c.isLetterOrNumber())
            out += c.toLower();
    return out;
}

QString kindOf(const QString &fileName) {
    const QString name = fileName.toLower();
    if (name.contains("apostila"))
        return "book";
    if (name.contains("slide"))
        return "slides";
    if (name.contains("mapa mental") || name.contains("mapa_mental"))
        return "map";
    // "Resumo", but not the hash ("Resumo de Mensagem").
    static const QRegularExpression summary(R"((^|[^\p{L}])resumos?(?!\p{L})(?! de mensage)(?! criptogr))");
    if (summary.match(name).hasMatch())
        return "summary";
    // Whole words only: "orquestração" and "XML-HttpRequest" aren't questions.
    // A chapter of the newer packages ("18. Manutenção de Sistemas: Questões
    // práticas...") is named after the syllabus, where "questões" means
    // matters: it is a list only when it says so.
    static const QRegularExpression numbered(R"(^\d+\.\s)");
    static const QRegularExpression list(R"((^|[^\p{L}])(simulados?(?!\p{L})|quest(ões|oes|ão|ao)\s+(comentad|estrat|de prova|in[eé]dit)|lista de quest|caderno de quest|question[aá]rios?(?!\p{L})))");
    static const QRegularExpression questions(R"((^|[^\p{L}])(simulados?|quest(ões|oes|ão|ao)|question[aá]rios?)(?!\p{L}))");
    if ((numbered.match(name).hasMatch() ? list : questions).match(name).hasMatch())
        return "questions";
    // A course's own chapter, as the newer packages name them: "6. HTTP".
    static const QRegularExpression chapter(R"(^\d+\.\s+\p{L})");
    if (chapter.match(fileName).hasMatch())
        return "book";
    return "other";
}

QString variantOf(const QString &fileName) {
    const QString name = fileName.toLower();
    if (name.contains("grifada"))
        return "grifada";
    if (name.contains("simplificada"))
        return "simplificada";
    return {};
}

QString baseOf(const QString &fileName) {
    QString name = fileName;
    static const QRegularExpression copy(R"([_ -]*(grifada|simplificada))", QRegularExpression::CaseInsensitiveOption);
    name.remove(copy);
    return name;
}

QString kindOfSection(const QString &title) {
    // "Questões práticas" are matters, and "Resumo de Mensagem" is a hash.
    static const QRegularExpression questions(R"(quest(ão|ões|oes)(?!\s+pr[aá]tic)|lista de|gabarito|simulado|exerc[ií]cio)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression summary(R"(resumo(?! de mensage)(?! criptogr)|mapa mental|roteiro de revisão|flashcard)", QRegularExpression::CaseInsensitiveOption);
    if (questions.match(title).hasMatch())
        return "questions";
    if (summary.match(title).hasMatch())
        return "summary";
    return "theory";
}

QList<Section> read(const QStringList &layoutPages, const QStringList &plainPages) {
    const int pages = plainPages.size();
    QList<Entry> entries;
    int tocEnd = -1;
    // The contents are on one of the first pages, under their heading or
    // made of dotted lines, and may run on to the next ones.
    for (int p = 0; p < std::min<qsizetype>(6, layoutPages.size()); ++p) {
        const QStringList lines = layoutPages[p].split('\n');
        const bool headed = std::any_of(lines.begin(), lines.end(), heading);
        const int led = std::count_if(lines.begin(), lines.end(), [](const QString &l) { return leader().match(l).hasMatch(); });
        static const QRegularExpression numberedLeader(R"((((\.\s?){3,}|…{2,}|-{4,}|_{4,})\s*|\S\s{6,})\d{1,4}\s*$)");
        const int paged = std::count_if(lines.begin(), lines.end(), [](const QString &l) { return numberedLeader.match(l).hasMatch(); });
        // Contents that run on fill the next page with numbered lines; an
        // ellipsis in the text doesn't.
        if (entries.size() ? paged < 2 : led < 2 && !headed)
            continue;
        if (!entries.isEmpty() && tocEnd != p - 1)
            break;  // a later list is the text's own
        const int before = entries.size();
        for (const QString &line : lines)
            if (!noise(line))
                if (const auto one = entry(line, headed || led >= 2, pages))
                    entries << *one;
        if (entries.size() > before)
            tocEnd = p;
        else if (!entries.isEmpty())
            break;
    }

    // The chapter's own name heads its contents, and the page header repeats it.
    for (int i = entries.size() - 1; i >= 0; --i)
        if (entries.size() > 1 && std::count_if(entries.begin(), entries.end(), [&](const Entry &e) { return folded(e.title) == folded(entries[i].title); }) > 1)
            entries.removeAt(i);
    QStringList folded;
    QList<QStringList> lines;
    for (const QString &page : plainPages) {
        folded << outline::folded(page);
        QStringList each;
        for (const QString &line : page.split('\n'))
            if (const QString f = outline::folded(line); f.size() >= 3)
                each << f;
        lines << each;
    }
    QList<Section> out;
    QList<int> shifts;
    int from = tocEnd + 1;
    for (const Entry &e : entries) {
        Section s{e.title, find(folded, lines, e.title, from), 0, kindOfSection(e.title)};
        if (s.page) {
            from = s.page - 1;
            if (e.page)
                shifts << s.page - e.page;
        }
        out << s;
    }
    // What wasn't found is where the contents said, as far as the others
    // show the course counts its pages.
    // Only a shift most of them agree on: the layout may put a number on
    // the wrong line.
    int shift = 0;
    for (const int one : shifts)
        if (std::count(shifts.begin(), shifts.end(), one) * 2 > shifts.size())
            shift = one;
    // Where the contents say, the title there, is surer than a heading
    // found later: a summary may repeat it.
    for (int i = 0; i < out.size(); ++i) {
        const int said = entries[i].page + shift;
        if (!entries[i].page || said < 1 || said > pages)
            continue;
        if (!out[i].page || folded[said - 1].contains(outline::folded(out[i].title).left(48)) || mentions(folded[said - 1], out[i].title))
            out[i].page = said;
    }
    // Still unknown, a section is where the one before it was, or else
    // right after the contents.
    for (int i = 0; i < out.size(); ++i)
        if (!out[i].page)
            out[i].page = i ? out[i - 1].page : std::min(pages, tocEnd + 2);
    // A section ends where the next one starts.
    for (int i = 0; i < out.size(); ++i) {
        if (!out[i].page)
            continue;
        int next = pages + 1;
        for (int j = i + 1; j < out.size(); ++j)
            if (out[j].page) {
                next = out[j].page;
                break;
            }
        out[i].pageEnd = std::max(out[i].page, std::min(pages, next - (next > out[i].page ? 1 : 0)));
    }
    spanHeadings(out);
    return out;
}

void spanHeadings(QList<Section> &parts) {
    for (qsizetype i = parts.size() - 2; i >= 0; --i) {
        Section &part = parts[i];
        if (!part.page || part.pageEnd != part.page || parts[i + 1].page != part.page || part.kind == "questions")
            continue;
        if (i == 0) {
            for (qsizetype j = 1; j < parts.size() && parts[j].kind != "questions"; ++j)
                part.pageEnd = std::max(part.pageEnd, parts[j].pageEnd);
        } else {
            part.pageEnd = std::max(part.pageEnd, parts[i + 1].pageEnd);
        }
    }
}

bool bareName(const QString &fileName) {
    QString name = fileName;
    name.remove(QRegularExpression(R"(\.pdf$)", QRegularExpression::CaseInsensitiveOption));
    // "Aula 03_007_Slide" says only where it is in the course.
    static const QRegularExpression bare(R"(^aula\s*\d+([_ ]\d+)?[_ ]*(apostila|slide|resumo|mapa mental)?([_ ](grifada|simplificada))?$)",
                                         QRegularExpression::CaseInsensitiveOption);
    return bare.match(name).hasMatch();
}

QString chapterOf(const QStringList &layoutPages) {
    for (int p = 0; p < std::min<qsizetype>(6, layoutPages.size()); ++p) {
        const QStringList lines = layoutPages[p].split('\n');
        for (int i = 0; i < lines.size(); ++i)
            if (heading(lines[i])) {
                // The nearest line above that isn't the page's header.
                for (int j = i - 1; j >= 0 && j >= i - 3; --j) {
                    const QString clean = lines[j].simplified();
                    static const QRegularExpression aula(R"(^aula\s*\d+$)", QRegularExpression::CaseInsensitiveOption);
                    if (clean.size() >= 4 && !noise(clean) && !aula.match(clean).hasMatch() && clean.size() <= 120)
                        return clean;
                }
                return {};
            }
    }
    return {};
}

QString titleOf(const QString &fileName, const QString &firstPage) {
    QString name = fileName;
    name.remove(QRegularExpression(R"(\.pdf$)", QRegularExpression::CaseInsensitiveOption));
    if (!bareName(fileName))
        return name.replace('_', ' ').simplified();
    QStringList words;
    for (const QString &line : firstPage.split('\n')) {
        const QString clean = line.simplified();
        if (clean.isEmpty() || noise(clean) || clean.size() < 3)
            continue;
        // The contents start: the title is over.
        static const QRegularExpression contents(R"(^(sum[aá]rio|[ií]ndice|conte[uú]do)\b|\.{4,}|…)", QRegularExpression::CaseInsensitiveOption);
        if (contents.match(clean).hasMatch())
            break;
        words << clean;
        if (words.join(' ').size() > 60 || words.size() == 3)
            break;
    }
    return words.isEmpty() ? name : words.join(" · ").left(120);
}

namespace {

const QRegularExpression &termPattern() {
    static const QRegularExpression pattern(R"((?<![\w-])([A-Za-z][A-Za-z0-9]*[A-Z][A-Za-z0-9]*|[A-Z]{2,}[0-9]*)(?![\w-]))");
    return pattern;
}

bool little(const QString &word) {
    static const QSet<QString> words{"de", "do", "da", "dos", "das", "o", "a", "os", "as", "e", "em", "no", "na", "nos", "nas", "um", "uma",
                                     "por", "para", "com", "que", "se", "ao", "à", "é", "como", "sobre", "entre", "sem", "pelo", "pela", "ou",
                                     "of", "the", "and", "to", "in", "on", "for", "with", "x", "vs"};
    return words.contains(word.toLower());
}

// A line that heads a subpart: short, alone, capitalised like a title, and
// none of what heads a question (the board, the exam, the options).
bool heading(const QString &line, const QString &before, const QString &after) {
    if (line.size() < 4 || line.size() > 70 || (!before.isEmpty() && !after.isEmpty()))
        return false;
    static const QRegularExpression ending(R"([.,;:?!)\-–]$)");
    static const QRegularExpression question(R"(^[a-eA-E]\)|\([^)]*[A-Z]{2,}[^)]*\)|t[ée]cnico|analista|auditor|oficial|agente|[áa]rea \d|banco|assistente|escritur|perito|profissional|inspetor|especialista|quest(ões|ao|ão)|cespe|cebraspe|fgv|fcc|vunesp|cesgranrio|banca|gabarito|tribunal|prefeitura|minist|secretaria|assembleia|procuradoria|aula|estrat[eé]gia|www|http|prof)",
                                             QRegularExpression::CaseInsensitiveOption);
    if (ending.match(line).hasMatch() || question.match(line).hasMatch())
        return false;
    static const QRegularExpression numbered(R"(^\d+(\.\d+)*\.?\s+)");
    const QString bare = QString(line).remove(numbered);
    const QStringList words = bare.split(' ', Qt::SkipEmptyParts);
    if (words.size() < 2 || words.size() > 9 || little(words.first()) || little(words.last()))
        return false;
    int letters = 0;
    for (const QChar c : bare)
        letters += c.isLetter();
    if (letters < 4)
        return false;
    // Each word that counts starts with a capital: a sentence broken at the
    // end of a line ("Sendo muito fácil") is not a heading.
    for (const QString &word : words)
        if (!little(word) && word.front().isLetter() && !word.front().isUpper())
            return false;
    return true;
}

} // namespace

QSet<QString> repeatedLines(const QStringList &plainPages) {
    QHash<QString, int> seen;
    for (const QString &page : plainPages) {
        QSet<QString> here;
        for (const QString &line : page.split('\n'))
            if (const QString clean = line.simplified(); !clean.isEmpty())
                here << clean;
        for (const QString &line : std::as_const(here))
            ++seen[line];
    }
    QSet<QString> out;
    for (auto it = seen.cbegin(); it != seen.cend(); ++it)
        if (it.value() > 2)
            out << it.key();
    return out;
}

QList<Term> termsOf(const QStringList &plainPages, int from, int to, const QSet<QString> &repeated) {
    QHash<QString, Term> terms, headings;
    QHash<QString, QHash<QString, int>> forms;  // the ways a term is written
    QStringList order;
    static const QRegularExpression numbered(R"(^\d+(\.\d+)*\.?\s+)");
    for (int page = std::max(1, from); page <= std::min<int>(to, plainPages.size()); ++page) {
        const QStringList lines = plainPages[page - 1].split('\n');
        for (int i = 0; i < lines.size(); ++i) {
            const QString line = lines[i].simplified();
            if (line.isEmpty() || repeated.contains(line))
                continue;
            for (auto it = termPattern().globalMatch(line); it.hasNext();) {
                const QString word = it.next().captured(1);
                if (word.size() < 2 || word.size() > 15)
                    continue;
                const QString key = word.toLower();
                Term &term = terms[key];
                if (!term.count) {
                    term.key = key;
                    term.page = page;
                }
                ++term.count;
                ++forms[key][word];
            }
            const QString before = i > 0 ? lines[i - 1].simplified() : QString(), after = i + 1 < lines.size() ? lines[i + 1].simplified() : QString();
            if (heading(line, before, after)) {
                const QString text = QString(line).remove(numbered);
                const QString key = '#' + text.toLower();
                if (!headings.contains(key)) {
                    headings[key] = {text, key, page, 0, true};
                    order << key;
                }
                ++headings[key].count;
            }
        }
    }
    QList<Term> out;
    for (auto it = terms.begin(); it != terms.end(); ++it) {
        const auto &ways = forms[it.key()];
        it->text = std::max_element(ways.cbegin(), ways.cend(), [](int a, int b) { return a < b; }).key();
        out << *it;
    }
    std::sort(out.begin(), out.end(), [](const Term &a, const Term &b) { return a.count != b.count ? a.count > b.count : a.key < b.key; });
    for (const QString &key : std::as_const(order))
        out << headings[key];
    return out;
}

QStringList keysOf(const QString &name) {
    QStringList keys;
    for (auto it = termPattern().globalMatch(name); it.hasNext();) {
        const QString word = it.next().captured(1).toLower();
        if (word.size() >= 2 && !keys.contains(word))
            keys << word;
    }
    static const QRegularExpression brackets(R"(\(([^)]+)\))");
    for (auto it = brackets.globalMatch(name); it.hasNext();) {
        const QString inside = it.next().captured(1).simplified().toLower();
        if (inside.contains(' ') && !keys.contains(inside))
            keys << inside;
    }
    // The name itself, as a heading would say it: "Infraestrutura como código".
    const QString bare = QString(name).remove(brackets).simplified().toLower();
    if (bare.contains(' ') && !keys.contains(bare))
        keys << bare;
    return keys;
}

namespace {

// The text with every run of what isn't a letter or digit as one space, in
// lower case and without accents, and where each of its characters came from.
QString searchable(const QString &text, QList<int> *from) {
    QString out;
    bool space = true;
    for (int i = 0; i < text.size(); ++i) {
        const QString base = QString(text[i]).normalized(QString::NormalizationForm_D);
        const QChar c = base.isEmpty() ? QChar() : base[0];
        if (c.isLetterOrNumber()) {
            out += c.toLower();
            if (from)
                *from << i;
            space = false;
        } else if (!space) {
            out += ' ';
            if (from)
                *from << i;
            space = true;
        }
    }
    return out;
}

} // namespace

Evidence evidenceOf(const QStringList &pages, int firstPage, const QString &topic, int budget) {
    Evidence out;
    // The words: the topic's own keys (SAML, "by design", its name), and the
    // words of its name that say something, so that "Balanceamento de carga"
    // finds "balanceamento" alone.
    QStringList keys;
    auto add = [&](const QString &key) {
        const QString k = searchable(key, nullptr).trimmed();
        if (k.size() >= 2 && !keys.contains(k))
            keys << k;
    };
    for (const QString &key : keysOf(topic))
        add(key);
    static const QRegularExpression word(R"([\p{L}\p{N}][\p{L}\p{N}-]*)");
    for (auto it = word.globalMatch(QString(topic).remove(QRegularExpression(R"(\([^)]*\))"))); it.hasNext();) {
        const QString w = it.next().captured(0);
        if (w.size() >= 4 && !little(w))
            add(w);
    }

    // The pages as one text, each under its number.
    QString text;
    QList<QPair<int, int>> starts;  // where each page starts, and its number
    for (int i = 0; i < pages.size(); ++i) {
        starts << qMakePair(int(text.size()), firstPage + i);
        text += pages[i].simplified() + '\n';
    }
    auto pageAt = [&](int at) {
        int page = firstPage;
        for (const auto &[start, number] : starts)
            if (start <= at)
                page = number;
        return page;
    };
    QList<int> from;
    const QString hay = searchable(text, &from);

    // Each word where it starts a word. A long word is looked for by its
    // stem, so that its other endings count (funções, função; variáveis,
    // variável; contêiner, contêineres); a short one, a sigla or a phrase,
    // whole: "ad" is never the start of "adm".
    QList<QPair<int, int>> hits;  // where in text, and which key
    for (int k = 0; k < keys.size(); ++k) {
        const bool whole = keys[k].size() < 5 || keys[k].contains(' ');
        const QString stem = whole ? keys[k] : keys[k].left(std::max(4, int(keys[k].size()) - 3));
        int count = 0;
        for (int at = hay.indexOf(stem); at >= 0; at = hay.indexOf(stem, at + 1)) {
            if (at > 0 && hay[at - 1] != ' ')
                continue;
            int end = at + stem.size();
            while (end < hay.size() && hay[end] != ' ')
                ++end;
            if (end - at - stem.size() > (whole ? 0 : 6))
                continue;
            hits << qMakePair(from[at], k);
            ++count;
        }
        out.counts << QString("%1 %2").arg(keys[k]).arg(count);
        out.hits += count;
    }

    // The passages around the words, joined where they meet, the richest first.
    struct Passage { int start, end; QSet<int> keys; int hits = 0; };
    std::sort(hits.begin(), hits.end());
    QList<Passage> passages;
    for (const auto &[at, k] : hits) {
        const int start = std::max(0, at - 350), end = std::min(int(text.size()), at + 550);
        if (!passages.isEmpty() && start <= passages.last().end) {
            passages.last().end = std::max(passages.last().end, end);
        } else {
            passages << Passage{start, end, {}, 0};
        }
        passages.last().keys << k;
        ++passages.last().hits;
    }
    const int opening = out.hits ? 700 : 2400;
    QString head = text.left(opening).simplified();
    QList<Passage> chosen;
    int used = head.size();
    QList<Passage> ranked = passages;
    std::stable_sort(ranked.begin(), ranked.end(), [](const Passage &a, const Passage &b) {
        return a.keys.size() != b.keys.size() ? a.keys.size() > b.keys.size() : a.hits > b.hits;
    });
    for (Passage p : ranked) {
        p.start = std::max(p.start, std::min(opening, int(text.size())));
        if (p.end <= p.start)
            continue;
        const int size = std::min(p.end - p.start, 1600);
        if (used + size > budget)
            continue;
        p.end = p.start + size;
        chosen << p;
        used += size;
    }
    std::sort(chosen.begin(), chosen.end(), [](const Passage &a, const Passage &b) { return a.start < b.start; });
    out.text = QString("[início, p. %1] %2").arg(firstPage).arg(head);
    for (const Passage &p : chosen)
        out.text += QString("\n[p. %1] …%2…").arg(pageAt(p.start)).arg(text.mid(p.start, p.end - p.start).simplified());
    return out;
}

} // namespace outline

