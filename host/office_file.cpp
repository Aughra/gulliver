// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#include "office_file.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <zlib.h>

namespace gulliver
{

    namespace
    {
        using kind = report_part::kind;

        // ---- Le ZIP : des fichiers compressés l'un derrière l'autre, puis leur table.

        void put(std::string& out, std::uint32_t value, int bytes)
        {
            for (int i = 0; i < bytes; ++i) out += static_cast<char>((value >> (8 * i)) & 0xff);
        }

        std::string deflated(const std::string& data)
        {
            z_stream z{};
            if (deflateInit2(&z, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK)
                throw std::runtime_error("the compressor does not start");
            std::string out(deflateBound(&z, static_cast<uLong>(data.size())), '\0');
            z.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
            z.avail_in = static_cast<uInt>(data.size());
            z.next_out = reinterpret_cast<Bytef*>(out.data());
            z.avail_out = static_cast<uInt>(out.size());
            const int code = deflate(&z, Z_FINISH);
            out.resize(z.total_out);
            deflateEnd(&z);
            if (code != Z_STREAM_END) throw std::runtime_error("the compression failed");
            return out;
        }

        std::string zipped(const std::vector<std::pair<std::string, std::string>>& files)
        {
            constexpr std::uint32_t day = (0u << 9) | (1u << 5) | 1u;     // 1er janvier 1980 : mêmes données, même fichier
            std::string out, table;
            for (const auto& [name, data] : files)
            {
                const std::string packed = deflated(data);
                const uLong crc = crc32(0L, reinterpret_cast<const Bytef*>(data.data()), static_cast<uInt>(data.size()));
                std::string common;
                put(common, 20, 2);                                       // version pour lire
                put(common, 0x0800, 2);                                   // noms en UTF-8
                put(common, 8, 2);                                        // deflate
                put(common, 0, 2);
                put(common, day, 2);
                put(common, static_cast<std::uint32_t>(crc), 4);
                put(common, static_cast<std::uint32_t>(packed.size()), 4);
                put(common, static_cast<std::uint32_t>(data.size()), 4);
                put(common, static_cast<std::uint32_t>(name.size()), 2);
                put(common, 0, 2);
                const std::uint32_t at = static_cast<std::uint32_t>(out.size());
                put(out, 0x04034b50, 4);
                out += common + name + packed;
                put(table, 0x02014b50, 4);
                put(table, 20, 2);
                table += common;
                put(table, 0, 2);                                         // commentaire
                put(table, 0, 2);                                         // disque
                put(table, 0, 2);
                put(table, 0, 4);
                put(table, at, 4);
                table += name;
            }
            const std::uint32_t at = static_cast<std::uint32_t>(out.size());
            out += table;
            put(out, 0x06054b50, 4);
            put(out, 0, 4);
            put(out, static_cast<std::uint32_t>(files.size()), 2);
            put(out, static_cast<std::uint32_t>(files.size()), 2);
            put(out, static_cast<std::uint32_t>(table.size()), 4);
            put(out, at, 4);
            put(out, 0, 2);
            return out;
        }

        // ---- Ce que les deux formats partagent.

        const std::string xml_head = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";
        const std::string office_ns = "http://schemas.openxmlformats.org/";

        std::string relation(int id, const std::string& what, const std::string& target)
        {
            return "<Relationship Id=\"rId" + std::to_string(id) + "\" Type=\"" + office_ns +
                "officeDocument/2006/relationships/" + what + "\" Target=\"" + target + "\"/>";
        }

        std::string relations(const std::string& all)
        {
            return xml_head + "<Relationships xmlns=\"" + office_ns + "package/2006/relationships\">" + all + "</Relationships>";
        }

        std::string content_types(const std::vector<std::pair<std::string, std::string>>& parts)
        {
            std::string out = xml_head + "<Types xmlns=\"" + office_ns + "package/2006/content-types\">"
                "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                "<Default Extension=\"xml\" ContentType=\"application/xml\"/>";
            for (const auto& [name, type] : parts)
                out += "<Override PartName=\"" + name + "\" ContentType=\"application/vnd.openxmlformats-officedocument." + type + "+xml\"/>";
            return out + "</Types>";
        }

        // Le caractère UTF-8 qui commence en at : sa longueur, ou 0 s'il est mal formé ou interdit en XML.
        size_t character(const std::string& text, size_t at)
        {
            const auto byte = [&](size_t i) { return static_cast<unsigned char>(text[i]); };
            const unsigned char first = byte(at);
            if (first < 0x80) return first >= 0x20 || first == '\t' || first == '\n' ? 1 : 0;
            const size_t n = first >= 0xf0 && first <= 0xf4 ? 4 : first >= 0xe0 && first < 0xf0 ? 3 : first >= 0xc2 && first < 0xe0 ? 2 : 0;
            if (n == 0 || at + n > text.size()) return 0;
            std::uint32_t code = first & (0xff >> (n + 1));
            for (size_t i = 1; i < n; ++i)
            {
                if ((byte(at + i) & 0xc0) != 0x80) return 0;
                code = (code << 6) | (byte(at + i) & 0x3f);
            }
            if ((n == 3 && code < 0x800) || (n == 4 && code < 0x10000) || code > 0x10ffff) return 0;
            if ((code >= 0xd800 && code < 0xe000) || code == 0xfffe || code == 0xffff) return 0;
            return n;
        }

        // ---- Word.

        const std::string word_ns = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";

        // Un passage de texte ; un retour à la ligne devient une vraie coupure.
        std::string run(const std::string& text, bool bold = false)
        {
            std::string out = std::string("<w:r>") + (bold ? "<w:rPr><w:b/></w:rPr>" : "");
            size_t at = 0;
            while (at <= text.size())
            {
                const size_t end = std::min(text.find('\n', at), text.size());
                if (at > 0) out += "<w:br/>";
                out += "<w:t xml:space=\"preserve\">" + office_text(text.substr(at, end - at)) + "</w:t>";
                at = end + 1;
            }
            return out + "</w:r>";
        }

        std::string word_line(const report_line& l, const std::string& properties)
        {
            return "<w:p>" + (properties.empty() ? "" : "<w:pPr>" + properties + "</w:pPr>") +
                (l.label.empty() ? "" : run(l.label + " ", true)) + run(l.text) + "</w:p>";
        }

        std::string style(const char* name) { return std::string("<w:pStyle w:val=\"") + name + "\"/>"; }

        // Les colonnes se partagent la page selon la longueur de leurs textes.
        std::vector<int> column_widths(const report_part& b, int page)
        {
            std::vector<double> weight;
            double total = 0;
            for (size_t c = 0; c < b.headers.size(); ++c)
            {
                size_t longest = b.headers[c].size();
                for (const auto& row : b.rows) if (c < row.size()) longest = std::max(longest, row[c].size());
                weight.push_back(static_cast<double>(std::clamp<size_t>(longest, 8, 60)));
                total += weight.back();
            }
            std::vector<int> out;
            for (const double w : weight) out.push_back(static_cast<int>(page * w / total));
            return out;
        }

        std::string table_borders()
        {
            std::string out = "<w:tblBorders>";
            for (const char* side : { "top", "left", "bottom", "right", "insideH", "insideV" })
                out += std::string("<w:") + side + " w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"A6A6A6\"/>";
            return out + "</w:tblBorders>";
        }

        std::string word_table(const report_part& b)
        {
            const std::vector<int> widths = column_widths(b, 9638);
            std::string out = "<w:tbl><w:tblPr><w:tblStyle w:val=\"Grille\"/><w:tblW w:w=\"9638\" w:type=\"dxa\"/>" +
                table_borders() + "<w:tblLayout w:type=\"fixed\"/></w:tblPr><w:tblGrid>";
            for (const int w : widths) out += "<w:gridCol w:w=\"" + std::to_string(w) + "\"/>";
            out += "</w:tblGrid>";
            const auto row = [&](const std::vector<std::string>& cells, bool head) {
                out += std::string("<w:tr><w:trPr><w:cantSplit/>") + (head ? "<w:tblHeader/>" : "") + "</w:trPr>";
                for (size_t c = 0; c < widths.size(); ++c)
                    out += "<w:tc><w:tcPr><w:tcW w:w=\"" + std::to_string(widths[c]) + "\" w:type=\"dxa\"/>" +
                        (head ? "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"DCE6F1\"/>" : "") + "</w:tcPr><w:p><w:pPr>" +
                        style("Cellule") + "</w:pPr>" + run(c < cells.size() ? cells[c] : "", head) + "</w:p></w:tc>";
                out += "</w:tr>";
            };
            row(b.headers, true);
            for (const auto& cells : b.rows) row(cells, false);
            return out + "</w:tbl>" + word_line({ "", "" }, style("Cellule"));
        }

        std::string word_style(const char* id, const char* name, const std::string& paragraph, const std::string& text)
        {
            return std::string("<w:style w:type=\"paragraph\" w:styleId=\"") + id + "\"><w:name w:val=\"" + name +
                "\"/><w:basedOn w:val=\"Normal\"/><w:qFormat/><w:pPr>" + paragraph + "</w:pPr><w:rPr>" + text + "</w:rPr></w:style>";
        }

        std::string word_styles()
        {
            const auto title = [](int level, const char* id, const char* size, const char* before) {
                return word_style(id, ("heading " + std::to_string(level)).c_str(), std::string("<w:keepNext/><w:keepLines/><w:spacing w:before=\"") + before +
                    "\" w:after=\"100\"/><w:outlineLvl w:val=\"" + std::to_string(level - 1) + "\"/>",
                    std::string("<w:b/><w:color w:val=\"1F3864\"/><w:sz w:val=\"") + size + "\"/>");
            };
            return xml_head + "<w:styles xmlns:w=\"" + word_ns + "\"><w:docDefaults><w:rPrDefault><w:rPr>"
                "<w:rFonts w:ascii=\"Arial\" w:hAnsi=\"Arial\" w:cs=\"Arial\"/><w:sz w:val=\"20\"/><w:lang w:val=\"fr-FR\"/>"
                "</w:rPr></w:rPrDefault><w:pPrDefault><w:pPr><w:spacing w:after=\"120\" w:line=\"264\" w:lineRule=\"auto\"/></w:pPr>"
                "</w:pPrDefault></w:docDefaults>"
                "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/><w:qFormat/>"
                "<w:rPr><w:rFonts w:ascii=\"Arial\" w:hAnsi=\"Arial\" w:cs=\"Arial\"/></w:rPr></w:style>" +
                title(1, "Titre1", "36", "0") + title(2, "Titre2", "28", "320") + title(3, "Titre3", "22", "220") +
                word_style("Puce", "List Bullet", "<w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"1\"/></w:numPr><w:spacing w:after=\"40\"/>", "") +
                word_style("Cellule", "Cellule", "<w:spacing w:before=\"20\" w:after=\"20\" w:line=\"240\" w:lineRule=\"auto\"/>", "<w:sz w:val=\"18\"/>") +
                word_style("Citation", "Citation brute", "<w:pBdr><w:left w:val=\"single\" w:sz=\"18\" w:space=\"8\" w:color=\"A6A6A6\"/></w:pBdr>"
                    "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"F2F2F2\"/><w:spacing w:line=\"240\" w:lineRule=\"auto\"/><w:ind w:left=\"200\"/>",
                    "<w:rFonts w:ascii=\"Courier New\" w:hAnsi=\"Courier New\" w:cs=\"Courier New\"/><w:noProof/><w:sz w:val=\"17\"/>") +
                "<w:style w:type=\"table\" w:styleId=\"Grille\"><w:name w:val=\"Table Grid\"/><w:tblPr>" + table_borders() +
                "<w:tblCellMar><w:left w:w=\"80\" w:type=\"dxa\"/><w:right w:w=\"80\" w:type=\"dxa\"/></w:tblCellMar></w:tblPr></w:style></w:styles>";
        }

        // ---- Le classeur.

        const std::string sheet_ns = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";

        std::string column_name(size_t index)
        {
            std::string out;
            for (++index; index > 0; index = (index - 1) / 26) out.insert(out.begin(), static_cast<char>('A' + (index - 1) % 26));
            return out;
        }

        // Une cellule tient 32 767 unités UTF-16 ; et « _x0041_ » s'y lit comme un caractère codé, à désamorcer.
        std::string cell_text(const std::string& text)
        {
            constexpr size_t most = 32000;
            std::string out;
            size_t units = 0;
            for (size_t at = 0; at < text.size();)
            {
                const size_t n = std::max<size_t>(1, character(text, at));
                units += n == 4 ? 2 : 1;
                if (units > most) return out + "… (coupé)";
                const auto coded = [&] {
                    if (at + 7 > text.size() || text[at] != '_' || text[at + 1] != 'x' || text[at + 6] != '_') return false;
                    return std::all_of(text.begin() + static_cast<std::ptrdiff_t>(at) + 2, text.begin() + static_cast<std::ptrdiff_t>(at) + 6,
                        [](unsigned char c) { return std::isxdigit(c) != 0; });
                };
                if (coded()) out += "_x005F";
                out.append(text, at, n);
                at += n;
            }
            return out;
        }

        std::string sheet_name(const std::string& text)
        {
            std::string out;
            for (const char c : text) if (std::string("[]:*?/\\'").find(c) == std::string::npos) out += c;
            return office_text(out);
        }

        std::string worksheet(const report_sheet& s)
        {
            std::string out = xml_head + "<worksheet xmlns=\"" + sheet_ns + "\"><sheetPr><pageSetUpPr fitToPage=\"1\"/></sheetPr>"
                "<sheetViews><sheetView workbookViewId=\"0\">"
                "<pane ySplit=\"1\" topLeftCell=\"A2\" activePane=\"bottomLeft\" state=\"frozen\"/></sheetView></sheetViews><cols>";
            for (size_t c = 0; c < s.widths.size(); ++c)
                out += "<col min=\"" + std::to_string(c + 1) + "\" max=\"" + std::to_string(c + 1) + "\" width=\"" +
                    std::to_string(s.widths[c]) + "\" customWidth=\"1\"/>";
            out += "</cols><sheetData>";
            size_t line = 0;
            const auto row = [&](const std::vector<json>& cells, int look) {
                ++line;
                out += "<row r=\"" + std::to_string(line) + "\">";
                for (size_t c = 0; c < cells.size(); ++c)
                {
                    if (cells[c].is_null()) continue;
                    const std::string where = "<c r=\"" + column_name(c) + std::to_string(line) + "\" s=\"" + std::to_string(look) + "\"";
                    // Un nombre reste un nombre ; tout le reste est un texte déclaré, qu'aucun tableur ne calcule.
                    if (cells[c].is_number()) out += where + "><v>" + cells[c].dump() + "</v></c>";
                    else out += where + " t=\"inlineStr\"><is><t xml:space=\"preserve\">" +
                        office_text(cell_text(cells[c].is_string() ? cells[c].as_string() : cells[c].dump())) + "</t></is></c>";
                }
                out += "</row>";
            };
            row(std::vector<json>(s.headers.begin(), s.headers.end()), 1);
            for (const auto& cells : s.rows) row(cells, 2);
            out += "</sheetData>";
            if (!s.headers.empty()) out += "<autoFilter ref=\"A1:" + column_name(s.headers.size() - 1) + std::to_string(line) + "\"/>";
            return out + "<pageSetup paperSize=\"9\" orientation=\"landscape\" fitToWidth=\"1\" fitToHeight=\"0\"/></worksheet>";
        }
    }

    std::string office_text(const std::string& text)
    {
        std::string out;
        for (size_t at = 0; at < text.size();)
        {
            const size_t n = character(text, at);
            if (n == 0)
            {
                // Un octet cassé se voit ; un caractère de commande disparaît.
                if (static_cast<unsigned char>(text[at]) >= 0x80) out += "\xef\xbf\xbd";
                ++at;
                continue;
            }
            switch (text[at])
            {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out.append(text, at, n);
            }
            at += n;
        }
        return out;
    }

    std::string office_document(const std::vector<report_part>& blocks)
    {
        std::string body;
        for (const report_part& b : blocks)
        {
            switch (b.type)
            {
            case kind::heading:
                body += word_line(b.lines[0], style(b.level <= 1 ? "Titre1" : b.level == 2 ? "Titre2" : "Titre3"));
                break;
            case kind::paragraph: body += word_line(b.lines[0], ""); break;
            case kind::list:
                for (const report_line& l : b.lines) body += word_line(l, style("Puce"));
                break;
            case kind::table: body += word_table(b); break;
            case kind::quote: body += word_line(b.lines[0], style("Citation")); break;
            }
        }
        const std::string document = xml_head + "<w:document xmlns:w=\"" + word_ns + "\" xmlns:r=\"" + office_ns +
            "officeDocument/2006/relationships\"><w:body>" + body + "<w:sectPr><w:footerReference w:type=\"default\" r:id=\"rId3\"/>"
            "<w:pgSz w:w=\"11906\" w:h=\"16838\"/><w:pgMar w:top=\"1134\" w:right=\"1134\" w:bottom=\"1134\" w:left=\"1134\" "
            "w:header=\"567\" w:footer=\"567\" w:gutter=\"0\"/></w:sectPr></w:body></w:document>";
        const std::string numbering = xml_head + "<w:numbering xmlns:w=\"" + word_ns + "\"><w:abstractNum w:abstractNumId=\"0\">"
            "<w:lvl w:ilvl=\"0\"><w:start w:val=\"1\"/><w:numFmt w:val=\"bullet\"/><w:lvlText w:val=\"•\"/><w:lvlJc w:val=\"left\"/>"
            "<w:pPr><w:ind w:left=\"360\" w:hanging=\"240\"/></w:pPr></w:lvl></w:abstractNum>"
            "<w:num w:numId=\"1\"><w:abstractNumId w:val=\"0\"/></w:num></w:numbering>";
        const std::string footer = xml_head + "<w:ftr xmlns:w=\"" + word_ns + "\"><w:p><w:pPr><w:jc w:val=\"center\"/></w:pPr>"
            "<w:fldSimple w:instr=\" PAGE \"><w:r><w:t>1</w:t></w:r></w:fldSimple></w:p></w:ftr>";
        return zipped({
            { "[Content_Types].xml", content_types({ { "/word/document.xml", "wordprocessingml.document.main" },
                { "/word/styles.xml", "wordprocessingml.styles" }, { "/word/numbering.xml", "wordprocessingml.numbering" },
                { "/word/footer1.xml", "wordprocessingml.footer" } }) },
            { "_rels/.rels", relations(relation(1, "officeDocument", "word/document.xml")) },
            { "word/document.xml", document },
            { "word/_rels/document.xml.rels", relations(relation(1, "styles", "styles.xml") +
                relation(2, "numbering", "numbering.xml") + relation(3, "footer", "footer1.xml")) },
            { "word/styles.xml", word_styles() },
            { "word/numbering.xml", numbering },
            { "word/footer1.xml", footer } });
    }

    std::string office_workbook(const std::vector<report_sheet>& sheets)
    {
        std::vector<std::pair<std::string, std::string>> types{ { "/xl/workbook.xml", "spreadsheetml.sheet.main" },
            { "/xl/styles.xml", "spreadsheetml.styles" } }, files;
        std::string list, links;
        for (size_t i = 0; i < sheets.size(); ++i)
        {
            const std::string n = std::to_string(i + 1);
            types.push_back({ "/xl/worksheets/sheet" + n + ".xml", "spreadsheetml.worksheet" });
            files.push_back({ "xl/worksheets/sheet" + n + ".xml", worksheet(sheets[i]) });
            list += "<sheet name=\"" + sheet_name(sheets[i].name) + "\" sheetId=\"" + n + "\" r:id=\"rId" + n + "\"/>";
            links += relation(static_cast<int>(i) + 1, "worksheet", "worksheets/sheet" + n + ".xml");
        }
        links += relation(static_cast<int>(sheets.size()) + 1, "styles", "styles.xml");
        const std::string look = "applyFont=\"1\" applyFill=\"1\" applyAlignment=\"1\"><alignment vertical=\"top\" wrapText=\"1\"/></xf>";
        const std::string styles = xml_head + "<styleSheet xmlns=\"" + sheet_ns + "\">"
            "<fonts count=\"2\"><font><sz val=\"10\"/><name val=\"Arial\"/></font>"
            "<font><b/><sz val=\"10\"/><color rgb=\"FFFFFFFF\"/><name val=\"Arial\"/></font></fonts>"
            "<fills count=\"3\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
            "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF1F3864\"/><bgColor indexed=\"64\"/></patternFill></fill></fills>"
            "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
            "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
            "<cellXfs count=\"3\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
            "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\" xfId=\"0\" " + look +
            "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\" " + look + "</cellXfs>"
            "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles></styleSheet>";
        std::vector<std::pair<std::string, std::string>> all{
            { "[Content_Types].xml", content_types(types) },
            { "_rels/.rels", relations(relation(1, "officeDocument", "xl/workbook.xml")) },
            { "xl/workbook.xml", xml_head + "<workbook xmlns=\"" + sheet_ns + "\" xmlns:r=\"" + office_ns +
                "officeDocument/2006/relationships\"><sheets>" + list + "</sheets></workbook>" },
            { "xl/_rels/workbook.xml.rels", relations(links) },
            { "xl/styles.xml", styles } };
        all.insert(all.end(), files.begin(), files.end());
        return zipped(all);
    }

}
