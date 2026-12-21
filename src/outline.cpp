#include "outline.h"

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
    if (name.contains("resumo"))
        return "summary";
    if (name.contains("simulado") || name.contains("quest"))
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
    static const QRegularExpression questions(R"(quest(ão|ões|oes)|lista de|gabarito|simulado|exerc[ií]cio)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression summary(R"(resumo|mapa mental|roteiro de revisão|flashcard)", QRegularExpression::CaseInsensitiveOption);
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
    return out;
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

} // namespace outline
