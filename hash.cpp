// ============================================================
// Реализация хеш-таблицы из ДЗ1 (линейное пробирование)
// ============================================================
#include "hash.h"

#include <cstring>
#include <algorithm>
#include <utility>

using namespace std;

// БАЗА: сравнение ключей (побайтово, как unsigned char)

int sravnit_klyuchi(string_view a, string_view b) {
    size_t n = min(a.size(), b.size());
    int c = memcmp(a.data(), b.data(), n);
    if (c != 0) return c;
    if (a.size() < b.size()) return -1;
    if (a.size() > b.size()) return  1;
    return 0;
}

// БАЗА: хеш-таблица (линейное пробирование)

HashTablica::HashTablica(HeshFunktsiya hf, size_t nachalnyy_razmer)
    : hesh_(move(hf)), m_(sleduyushchaya_stepen_dvoyki(nachalnyy_razmer)),
      kolichestvo_(0), nadgrobiy_(0),
      klyuchi_(m_), znacheniya_(m_), sostoyaniya_(m_, PUSTO) {}

RezultatVstavki HashTablica::vstavka(const Klyuch& k, Znachenie z) {
    if ((kolichestvo_ + nadgrobiy_ + 1) * 10 > m_ * 7) pereshesti(m_ * 2);
    bool naydeno = false;
    size_t pozitsiya = probirovanie(k, true, naydeno);
    if (naydeno) { znacheniya_[pozitsiya] = z; return RezultatVstavki::Obnovlen; }
    if (sostoyaniya_[pozitsiya] == NADGROBIE) --nadgrobiy_;
    klyuchi_[pozitsiya] = k; znacheniya_[pozitsiya] = z;
    sostoyaniya_[pozitsiya] = ZANYATO;
    ++kolichestvo_;
    return RezultatVstavki::Novyy;
}

bool HashTablica::poisk(const Klyuch& k, Znachenie& vyhod) const {
    bool naydeno = false;
    size_t pozitsiya = probirovanie(k, false, naydeno);
    if (!naydeno) return false;
    vyhod = znacheniya_[pozitsiya];
    return true;
}

RezultatUdaleniya HashTablica::udalenie(const Klyuch& k) {
    bool naydeno = false;
    size_t pozitsiya = probirovanie(k, false, naydeno);
    if (!naydeno) return RezultatUdaleniya::Otsutstvoval;
    sostoyaniya_[pozitsiya] = NADGROBIE;
    --kolichestvo_; ++nadgrobiy_;
    if (nadgrobiy_ > kolichestvo_ && nadgrobiy_ * 10 > m_) pereshesti(m_);
    return RezultatUdaleniya::Udalen;
}

size_t HashTablica::razmer() const { return kolichestvo_; }

// Обход по порядку ключей: хеш-таблица порядок не поддерживает,
// поэтому собираем все пары и сортируем. Стоимость O(n log n).
void HashTablica::obhod_po_poryadku(const function<bool(const Klyuch&, Znachenie)>& obrabotchik) const {
    vector<pair<const Klyuch*, Znachenie>> vremenno;
    vremenno.reserve(kolichestvo_);
    for (size_t i = 0; i < m_; ++i)
        if (sostoyaniya_[i] == ZANYATO)
            vremenno.emplace_back(&klyuchi_[i], znacheniya_[i]);
    sort(vremenno.begin(), vremenno.end(),
         [](const auto& a, const auto& b){ return sravnit_klyuchi(*a.first, *b.first) < 0; });
    for (auto& p : vremenno) if (!obrabotchik(*p.first, p.second)) return;
}

// Вспомогательные методы

size_t HashTablica::sleduyushchaya_stepen_dvoyki(size_t x) {
    size_t p = 1; while (p < x) p <<= 1; return p;
}

size_t HashTablica::domashnyaya_pozitsiya(string_view k) const {
    return hesh_(k) & (m_ - 1);
}

size_t HashTablica::probirovanie(string_view k, bool dlya_vstavki, bool& naydeno) const {
    naydeno = false;
    size_t start = domashnyaya_pozitsiya(k);
    size_t pervyy_nadgrob = SIZE_MAX;
    for (size_t shag = 0; shag < m_; ++shag) {
        size_t pozitsiya = (start + shag) & (m_ - 1);
        if (sostoyaniya_[pozitsiya] == PUSTO) {
            if (dlya_vstavki && pervyy_nadgrob != SIZE_MAX) return pervyy_nadgrob;
            return pozitsiya;
        }
        if (sostoyaniya_[pozitsiya] == NADGROBIE) {
            if (dlya_vstavki && pervyy_nadgrob == SIZE_MAX) pervyy_nadgrob = pozitsiya;
            continue;
        }
        if (sravnit_klyuchi(klyuchi_[pozitsiya], k) == 0) { naydeno = true; return pozitsiya; }
    }
    return dlya_vstavki && pervyy_nadgrob != SIZE_MAX ? pervyy_nadgrob : m_;
}

void HashTablica::pereshesti(size_t novyy_razmer) {
    novyy_razmer = sleduyushchaya_stepen_dvoyki(novyy_razmer);
    vector<Klyuch>     novye_klyuchi(novyy_razmer);
    vector<Znachenie>  novye_znacheniya(novyy_razmer);
    vector<uint8_t>    novye_sostoyaniya(novyy_razmer, PUSTO);
    size_t novoe_kolichestvo = 0;
    for (size_t i = 0; i < m_; ++i) {
        if (sostoyaniya_[i] != ZANYATO) continue;
        size_t pozitsiya = hesh_(klyuchi_[i]) & (novyy_razmer - 1);
        while (novye_sostoyaniya[pozitsiya] == ZANYATO)
            pozitsiya = (pozitsiya + 1) & (novyy_razmer - 1);
        novye_klyuchi[pozitsiya] = move(klyuchi_[i]);
        novye_znacheniya[pozitsiya] = znacheniya_[i];
        novye_sostoyaniya[pozitsiya] = ZANYATO;
        ++novoe_kolichestvo;
    }
    klyuchi_ = move(novye_klyuchi); znacheniya_ = move(novye_znacheniya);
    sostoyaniya_ = move(novye_sostoyaniya);
    m_ = novyy_razmer; kolichestvo_ = novoe_kolichestvo; nadgrobiy_ = 0;
}

pair<double, size_t> HashTablica::probe_stats() const {
    size_t cnt = 0, mx = 0;
    double sum = 0.0;
    for (size_t i = 0; i < m_; ++i) {
        if (sostoyaniya_[i] != ZANYATO) continue;
        size_t start = domashnyaya_pozitsiya(klyuchi_[i]);
        size_t shag = 0;
        while (((start + shag) & (m_ - 1)) != i) ++shag;
        ++shag;                        // включая успешную пробу
        sum += (double)shag;
        ++cnt;
        if (shag > mx) mx = shag;
    }
    return {cnt ? sum / cnt : 0.0, mx};
}