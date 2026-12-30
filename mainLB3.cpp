// ============================================================
// Р3. Спам-фильтр: хеш-таблица + k ближайших
// Вариант 30 (Попков): линейное пробирование, FNV-1a, seed 43342
// ============================================================
// Хеш-таблица — из ДЗ1, подключена как модуль "hash.h".
// Куча — собственный шаблон "heap.h".
// Хеш-функция FNV-1a передаётся таблице параметром.
// ============================================================
// ЗАПУСК:
//   solution --method sort|heap|select IN OUT
//   solution --method sort|heap|select --metric base|jaccard|cosine IN OUT
//   solution --method sort|heap|select --bench IN OUT
//   solution --method sort|heap|select --eval IN
// ============================================================

#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cctype>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>
#include <functional>
#include <memory>
#include <algorithm>
#include <utility>
#include <random>
#include <fstream>
#include <iostream>
#include <iterator>
#include <chrono>
#include <map>
#include <set>
#include <iomanip>

#include "hash.h"
#include "heap.h"

using namespace std;

// ---------- FNV-1a (64-битная) ----------
uint64_t fnv1a_64(string_view s) {
    uint64_t h = 14695981039346656037ull;
    for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; }
    return h;
}

// ---------- Словарь «слово → id» на хеш-таблице из ДЗ1 ----------
class Dictionary {
    HashTablica table_;
    int next_id_ = 0;
public:
    Dictionary() : table_(HeshFunktsiya(fnv1a_64)) {}
    int get_or_add(const string& w) {
        Znachenie v;
        if (table_.poisk(w, v)) return (int)v;
        int id = next_id_++;
        table_.vstavka(w, id);
        return id;
    }
    size_t size() const { return table_.razmer(); }
    size_t table_size() const { return table_.razmer_tablicy(); }
    size_t tombs() const { return table_.chislo_nadgrobiy(); }
    pair<double, size_t> probe_stats() const { return table_.probe_stats(); }
};

// ---------- Токенизация (UTF-8, буквы+цифры, нижний регистр) ----------
static size_t lower_char_at(string_view s, size_t i, char* out) {
    unsigned char c = (unsigned char)s[i];
    if (c >= 'A' && c <= 'Z') { out[0] = (char)(c - 'A' + 'a'); return 1; }
    if (c >= 'a' && c <= 'z') { out[0] = (char)c; return 1; }
    if (c >= '0' && c <= '9') { out[0] = (char)c; return 1; }
    if (c < 0x80) return 0;
    if (i + 1 >= s.size()) return 0;
    unsigned char c1 = (unsigned char)s[i+1];
    // А-П (D0 90..9F) → а-п (D0 B0..BF)
    if (c == 0xD0 && c1 >= 0x90 && c1 <= 0x9F) { out[0]=0xD0; out[1]=char(c1+0x20); return 2; }
    // Ё (D0 81) → ё (D1 91)
    if (c == 0xD0 && c1 == 0x81) { out[0]=0xD1; out[1]=char(0x91); return 2; }
    // Р-Я (D0 A0..AF) → р-я (D1 80..8F)
    if (c == 0xD0 && c1 >= 0xA0 && c1 <= 0xAF) { out[0]=0xD1; out[1]=char(c1-0xA0+0x80); return 2; }
    // а-п (D0 B0..BF)
    if (c == 0xD0 && c1 >= 0xB0 && c1 <= 0xBF) { out[0]=c; out[1]=char(c1); return 2; }
    // р-я (D1 80..8F)
    if (c == 0xD1 && c1 >= 0x80 && c1 <= 0x8F) { out[0]=c; out[1]=char(c1); return 2; }
    // ё (D1 91)
    if (c == 0xD1 && c1 == 0x91) { out[0]=c; out[1]=char(c1); return 2; }
    return 0;
}

static vector<string> tokenize(string_view text) {
    vector<string> words;
    size_t i = 0;
    while (i < text.size()) {
        char buf[4];
        size_t len = lower_char_at(text, i, buf);
        if (len == 0) { ++i; continue; }
        string w; w.append(buf, len); i += len;
        while (i < text.size()) {
            len = lower_char_at(text, i, buf);
            if (len == 0) break;
            w.append(buf, len); i += len;
        }
        words.push_back(move(w));
    }
    return words;
}

// ---------- Сообщение ----------
struct Message {
    string label;
    int line_num;
    vector<int> word_ids;
    vector<pair<int,int>> word_freqs;
};

static Message process_message(const string& text, const string& label,
                                int line_num, Dictionary& dict) {
    auto words = tokenize(text);
    vector<int> ids; ids.reserve(words.size());
    for (const auto& w : words) ids.push_back(dict.get_or_add(w));
    sort(ids.begin(), ids.end());
    vector<int> uniq;
    for (int id : ids) if (uniq.empty() || uniq.back() != id) uniq.push_back(id);
    vector<pair<int,int>> freqs;
    size_t j = 0;
    for (int id : uniq) {
        int cnt = 0;
        while (j < ids.size() && ids[j] == id) { ++cnt; ++j; }
        freqs.push_back({id, cnt});
    }
    return {label, line_num, move(uniq), move(freqs)};
}

// ---------- Расстояния ----------
static int intersection_size(const vector<int>& a, const vector<int>& b) {
    int c = 0; size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i] < b[j]) ++i;
        else if (a[i] > b[j]) ++j;
        else { ++c; ++i; ++j; }
    }
    return c;
}

static int64_t sym_diff(const vector<int>& a, const vector<int>& b) {
    return (int64_t)a.size() + (int64_t)b.size() - 2 * intersection_size(a, b);
}

static double jaccard(const vector<int>& a, const vector<int>& b) {
    int inter = intersection_size(a, b);
    int uni = (int)a.size() + (int)b.size() - inter;
    if (uni == 0) return 0.0;
    return 1.0 - (double)inter / uni;
}

static double cosine(const vector<pair<int,int>>& a, const vector<pair<int,int>>& b) {
    long long dot = 0;
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i].first < b[j].first) ++i;
        else if (a[i].first > b[j].first) ++j;
        else { dot += (long long)a[i].second * b[j].second; ++i; ++j; }
    }
    long long na = 0, nb = 0;
    for (auto& p : a) na += (long long)p.second * p.second;
    for (auto& p : b) nb += (long long)p.second * p.second;
    if (na == 0 || nb == 0) return 1.0;
    double c = (double)dot / sqrt((double)na * nb);
    return 1.0 - c;
}

static double compute_distance(const Message& a, const Message& b, const string& metric) {
    if (metric == "base")         return (double)sym_diff(a.word_ids, b.word_ids);
    if (metric == "jaccard")      return jaccard(a.word_ids, b.word_ids);
    return cosine(a.word_freqs, b.word_freqs);
}

// ---------- Кандидат и три способа выбора ----------
struct Candidate { double dist; int line; int train_idx; };

static bool cand_less(const Candidate& a, const Candidate& b) {
    if (a.dist != b.dist) return a.dist < b.dist;
    return a.line < b.line;
}

using CandLessFn = bool(*)(const Candidate&, const Candidate&);

static vector<Candidate> select_sort(vector<Candidate>& c, int k) {
    sort(c.begin(), c.end(), cand_less);
    if ((int)c.size() > k) c.resize(k);
    return c;
}

static vector<Candidate> select_heap(const vector<Candidate>& c, int k) {
    MaxHeap<Candidate, CandLessFn> h(cand_less);
    for (const Candidate& x : c) {
        if ((int)h.size() < k) h.push(x);
        else if (cand_less(x, h.top())) { h.pop(); h.push(x); }
    }
    return h.extract_sorted();
}

static mt19937_64 rng_select(43342);

static void quickselect(vector<Candidate>& a, int k) {
    int n = (int)a.size();
    if (k <= 0 || k >= n) return;
    int target = k - 1;
    int left = 0, right = n - 1;
    while (left < right) {
        int pidx = left + (int)(rng_select() % (right - left + 1));
        swap(a[pidx], a[right]);
        Candidate pivot = a[right];
        int i = left - 1;
        for (int j = left; j < right; ++j)
            if (cand_less(a[j], pivot)) { ++i; swap(a[i], a[j]); }
        swap(a[i+1], a[right]);
        int p = i + 1;
        if (target == p) return;
        if (target < p) right = p - 1; else left = p + 1;
    }
}

static vector<Candidate> select_quick(const vector<Candidate>& c, int k) {
    vector<Candidate> a = c;
    if ((int)a.size() <= k) { sort(a.begin(), a.end(), cand_less); return a; }
    quickselect(a, k);
    vector<Candidate> r(a.begin(), a.begin() + k);
    sort(r.begin(), r.end(), cand_less);
    return r;
}

// ---------- Голосование с разрешением ничьей ----------
static string vote_winner(const vector<Candidate>& top, const vector<Message>& train) {
    map<string, int> votes;
    for (const auto& c : top) votes[train[c.train_idx].label]++;
    int maxv = 0;
    for (auto& [l, cnt] : votes) if (cnt > maxv) maxv = cnt;
    for (const auto& c : top)
        if (votes[train[c.train_idx].label] == maxv)
            return train[c.train_idx].label;
    return "";
}

// ---------- Разбор строк ----------
static vector<string> split_lines(const string& content) {
    vector<string> lines;
    size_t pos = 0;
    while (pos < content.size()) {
        size_t nl = content.find('\n', pos);
        if (nl == string::npos) nl = content.size();
        lines.emplace_back(content, pos, nl - pos);
        pos = nl + 1;
    }
    for (auto& l : lines) if (!l.empty() && l.back() == '\r') l.pop_back();
    return lines;
}

static string trim(const string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
    while (b > a && (s[b-1] == ' ' || s[b-1] == '\t')) --b;
    return s.substr(a, b - a);
}

// ---------- Основной режим ----------
static int process_input(const string& method, const string& metric,
                         const string& in_file, const string& out_file, bool bench) {
    auto t0 = chrono::steady_clock::now();

    ifstream fin(in_file, ios::binary);
    if (!fin) { cerr << "Не удалось открыть входной файл: " << in_file << "\n"; return 1; }
    string content((istreambuf_iterator<char>(fin)), istreambuf_iterator<char>());
    fin.close();

    auto t1 = chrono::steady_clock::now();
    double read_ms = chrono::duration<double, milli>(t1 - t0).count();

    auto lines = split_lines(content);

    int first_ne = 0, second_ne = 0;
    for (int i = 0; i < (int)lines.size(); ++i) {
        if (!trim(lines[i]).empty()) {
            if (first_ne == 0) first_ne = i + 1;
            else { second_ne = i + 1; break; }
        }
    }

    ofstream fout(out_file);
    if (!fout) { cerr << "Не удалось открыть выходной файл: " << out_file << "\n"; return 1; }

    bool header_ok = true;
    int header_err_line = 0;
    int K = -1;

    if (first_ne == 0) {
        header_ok = false; header_err_line = (int)lines.size() + 1;
    } else {
        string l1 = trim(lines[first_ne - 1]);
        if (l1.size() >= 2 && l1[0] == 'K' && (l1[1] == ' ' || l1[1] == '\t')) {
            string rest = trim(l1.substr(2));
            bool all_digits = !rest.empty();
            for (char c : rest) if (!isdigit((unsigned char)c)) { all_digits = false; break; }
            if (all_digits) {
                try {
                    long long v = stoll(rest);
                    if (v >= 1 && v <= 1000000000LL) K = (int)v;
                    else { header_ok = false; header_err_line = first_ne; }
                } catch (...) { header_ok = false; header_err_line = first_ne; }
            } else { header_ok = false; header_err_line = first_ne; }
        } else { header_ok = false; header_err_line = first_ne; }

        if (header_ok) {
            if (second_ne == 0) {
                header_ok = false; header_err_line = (int)lines.size() + 1;
            } else if (trim(lines[second_ne - 1]) != "TRAIN") {
                header_ok = false; header_err_line = second_ne;
            }
        }
    }

    if (!header_ok) {
        fout << "ERROR " << header_err_line << " bad_header\n";
        if (bench) cerr << "чтение=" << fixed << setprecision(3) << read_ms << "мс\n";
        return 0;
    }

    Dictionary dict;
    vector<Message> train;
    vector<string> queries;
    vector<pair<int, string>> error_lines;

    int mode = 0;
    for (int i = second_ne; i < (int)lines.size(); ++i) {
        string t = trim(lines[i]);
        if (t.empty()) continue;

        if (mode == 0) {
            if (t == "QUERY") { mode = 1; continue; }

            size_t sep = lines[i].find("||");
            if (sep == string::npos) {
                error_lines.push_back({i + 1, "bad_train_line"});
                continue;
            }
            string label = trim(lines[i].substr(0, sep));
            string text = lines[i].substr(sep + 2);

            bool label_ok = !label.empty();
            for (char c : label) if (c == ' ' || c == '\t') { label_ok = false; break; }
            if (!label_ok) {
                error_lines.push_back({i + 1, "bad_train_line"});
                continue;
            }
            train.push_back(process_message(text, label, i + 1, dict));
        } else {
            queries.push_back(lines[i]);
        }
    }

    auto t2 = chrono::steady_clock::now();
    double dict_ms = chrono::duration<double, milli>(t2 - t1).count();

    for (auto& [ln, code] : error_lines)
        fout << "ERROR " << ln << " " << code << "\n";

        double select_ms = 0.0;

    for (size_t qi = 0; qi < queries.size(); ++qi) {
        auto q = process_message(queries[qi], "", 0, dict);

        if (train.empty()) {
            fout << "Q " << (qi + 1) << " -\n";
            continue;
        }

        vector<Candidate> cands;
        cands.reserve(train.size());
        for (size_t i = 0; i < train.size(); ++i) {
            double d = compute_distance(q, train[i], metric);
            cands.push_back({d, train[i].line_num, (int)i});
        }

        // Засекаем чистое время выбора k ближайших соседей
        auto ts0 = chrono::steady_clock::now();
        vector<Candidate> top;
        if (method == "sort")        top = select_sort(cands, K);
        else if (method == "heap")   top = select_heap(cands, K);
        else                          top = select_quick(cands, K);
        auto ts1 = chrono::steady_clock::now();
        select_ms += chrono::duration<double, milli>(ts1 - ts0).count();

        string winner = vote_winner(top, train);

        fout << "Q " << (qi + 1) << " " << winner;
        for (const auto& c : top) {
            fout << " " << c.line << ":";
            if (metric == "base") fout << (long long)c.dist;
            else fout << fixed << setprecision(10) << c.dist;
        }
        fout << "\n";
    }

    auto t3 = chrono::steady_clock::now();
    double proc_ms = chrono::duration<double, milli>(t3 - t2).count();
    double dist_ms = proc_ms - select_ms;
    auto [avg_probe, max_probe] = dict.probe_stats();

    // Вывод замеров в консоль при каждом запуске (в выходной файл OUT не попадает)
    cerr << "----------------------------------------\n"
         << "Метод выбора: " << method << " | Метрика: " << metric << "\n"
         << "Обучающих писем: " << train.size() << " | Запросов: " << queries.size() << " | K = " << K << "\n"
         << fixed << setprecision(3)
         << "1. Чтение файла:       " << read_ms << " мс\n"
         << "2. Построение словаря: " << dict_ms << " мс (слов: " << dict.size() << ", таблица: " << dict.table_size() << ", надгробий: " << dict.tombs() << ")\n"
         << "   проба: средняя=" << avg_probe << ", макс=" << max_probe << "\n"
         << "3. Подсчёт расстояний: " << dist_ms << " мс\n"
         << "4. Выбор k ближайших:  " << select_ms << " мс\n"
         << "ИТОГО:                 " << (read_ms + dict_ms + proc_ms) << " мс\n"
         << "----------------------------------------\n";

    return 0;
}
// ---------- Повышенный уровень 2: матрица ошибок (LOO) ----------
static int eval(const string& method, const string& metric, const string& in_file) {
    ifstream fin(in_file, ios::binary);
    if (!fin) { cerr << "Не удалось открыть входной файл: " << in_file << "\n"; return 1; }
    string content((istreambuf_iterator<char>(fin)), istreambuf_iterator<char>());
    fin.close();

    auto lines = split_lines(content);
    int first_ne = 0, second_ne = 0;
    for (int i = 0; i < (int)lines.size(); ++i)
        if (!trim(lines[i]).empty()) {
            if (first_ne == 0) first_ne = i + 1;
            else { second_ne = i + 1; break; }
        }
    if (first_ne == 0 || second_ne == 0) { cerr << "Некорректный заголовок файла\n"; return 1; }
    string l1 = trim(lines[first_ne - 1]);
    if (l1.size() < 2 || l1[0] != 'K') { cerr << "Некорректный заголовок: ожидается K <число>\n"; return 1; }
    if (trim(lines[second_ne - 1]) != "TRAIN") { cerr << "Некорректный заголовок: ожидается TRAIN\n"; return 1; }

    Dictionary dict;
    vector<Message> train;
    for (int i = second_ne; i < (int)lines.size(); ++i) {
        string t = trim(lines[i]);
        if (t.empty()) continue;
        if (t == "QUERY") break;
        size_t sep = lines[i].find("||");
        if (sep == string::npos) continue;
        string label = trim(lines[i].substr(0, sep));
        string text = lines[i].substr(sep + 2);
        bool label_ok = !label.empty();
        for (char c : label) if (c == ' ' || c == '\t') { label_ok = false; break; }
        if (!label_ok) continue;
        train.push_back(process_message(text, label, i + 1, dict));
    }
    if (train.empty()) { cerr << "Нет валидных обучающих писем\n"; return 1; }

    set<string> labels;
    for (auto& m : train) labels.insert(m.label);

    vector<int> ks = {1, 3, 5, 7, 9};
    for (int k : ks) {
        map<string, map<string, int>> confusion;
        for (auto& l : labels) for (auto& l2 : labels) confusion[l][l2] = 0;

        for (size_t i = 0; i < train.size(); ++i) {
            vector<Candidate> cands;
            cands.reserve(train.size() - 1);
            for (size_t j = 0; j < train.size(); ++j) {
                if (i == j) continue;
                double d = compute_distance(train[i], train[j], metric);
                cands.push_back({d, train[j].line_num, (int)j});
            }

            vector<Candidate> top;
            if (method == "sort")        top = select_sort(cands, k);
            else if (method == "heap")   top = select_heap(cands, k);
            else                          top = select_quick(cands, k);

            string winner = vote_winner(top, train);
            if (!winner.empty())
                confusion[train[i].label][winner]++;
        }

        cout << "\n=== k = " << k << " (метод=" << method << ", метрика=" << metric << ") ===\n";
        cout << "Матрица ошибок (строки — истинный класс, столбцы — предсказанный):\n";
        cout << setw(10) << "";
        for (auto& l : labels) cout << setw(10) << l;
        cout << "\n";
        for (auto& actual : labels) {
            cout << setw(10) << actual;
            for (auto& pred : labels) cout << setw(10) << confusion[actual][pred];
            cout << "\n";
        }
        cout << "\nМетрики по классам:\n";
        for (auto& cls : labels) {
            int tp = confusion[cls][cls], fn = 0, fp = 0;
            for (auto& l : labels) if (l != cls) {
                fn += confusion[cls][l];
                fp += confusion[l][cls];
            }
            cout << "  " << cls << ": TP=" << tp << " FN=" << fn << " FP=" << fp;
            if (tp + fp > 0) cout << " точность=" << fixed << setprecision(3) << (double)tp / (tp + fp);
            if (tp + fn > 0) cout << " полнота="  << fixed << setprecision(3) << (double)tp / (tp + fn);
            cout << "\n";
        }
        if (labels.count("ham") && labels.count("spam") && labels.count("phish")) {
            cout << "\nКритичные ошибки спам-фильтра:\n";
            cout << "  FP (ham → spam/phish): "
                 << confusion["ham"]["spam"] + confusion["ham"]["phish"] << "\n";
            cout << "  FN (spam/phish → ham): "
                 << confusion["spam"]["ham"] + confusion["phish"]["ham"] << "\n";
        }
    }
    return 0;
}
// ---------- main ----------
int main(int argc, char** argv) {
    try {
        string method, metric = "base";
        bool eval_mode = false, bench_mode = false;
        vector<string> pos;

        for (int i = 1; i < argc; ++i) {
            string a = argv[i];
            if      (a == "--method" && i + 1 < argc) method = argv[++i];
            else if (a == "--metric" && i + 1 < argc) metric = argv[++i];
            else if (a == "--eval")                    eval_mode = true;
            else if (a == "--bench")                   bench_mode = true;
            else                                        pos.push_back(a);
        }

        if (method != "sort" && method != "heap" && method != "select") {
            cerr << "Использование:\n"
                 << "  solution --method sort|heap|select [--metric base|jaccard|cosine] [--bench] IN OUT\n"
                 << "  solution --method sort|heap|select [--metric ...] --eval IN\n";
            return 2;
        }
        if (metric != "base" && metric != "jaccard" && metric != "cosine") {
            cerr << "Неизвестная метрика: " << metric << "\n"; return 2;
        }
        if (eval_mode) {
            if (pos.size() < 1) { cerr << "Для --eval нужен входной файл IN\n"; return 2; }
            return eval(method, metric, pos[0]);
        }
        if (pos.size() < 2) { cerr << "Нужны два аргумента: IN и OUT\n"; return 2; }
        return process_input(method, metric, pos[0], pos[1], bench_mode);
    } catch (const exception& e) {
        cerr << "Ошибка: " << e.what() << "\n"; return 1;
    } catch (...) {
        cerr << "Неизвестная ошибка\n"; return 1;
    }
}