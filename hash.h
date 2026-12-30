// ============================================================
// Хеш-таблица из ДЗ1 (линейное пробирование)
// ============================================================
// Отдельный модуль. Хеш-функция передаётся параметром —
// в ДЗ1 подставляется hesh31, в Р3 — fnv1a_64.
// Схема разрешения коллизий: линейное пробирование (h + i) mod m.
// Надгробия при удалении, порог 0.7, рост ×2.
// ============================================================
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <functional>
#include <utility>
#include <algorithm>

using namespace std;

// БАЗА: ключи, интерфейс

using Klyuch = string;
using Znachenie = int64_t;

enum class RezultatVstavki { Novyy, Obnovlen };
enum class RezultatUdaleniya { Udalen, Otsutstvoval };

// Общий интерфейс словаря — для всех трёх реализаций ДЗ1.
// В Р3 не используется (там HashTablica вызывается напрямую).
class ISlovar {
public:
    virtual ~ISlovar() = default;
    virtual RezultatVstavki vstavka(const Klyuch& k, Znachenie z) = 0;
    virtual bool          poisk(const Klyuch& k, Znachenie& vyhod) const = 0;
    virtual RezultatUdaleniya udalenie(const Klyuch& k) = 0;
    virtual size_t        razmer() const = 0;
    virtual void obhod_po_poryadku(const function<bool(const Klyuch&, Znachenie)>& obrabotchik) const = 0;
};

int sravnit_klyuchi(string_view a, string_view b);

// Хеш-функция — параметр таблицы, возвращает 64-битное беззнаковое.
using HeshFunktsiya = function<uint64_t(string_view)>;

// БАЗА: хеш-таблица (линейное пробирование)

class HashTablica : public ISlovar {
public:
    HashTablica(HeshFunktsiya hf, size_t nachalnyy_razmer = 16);

    RezultatVstavki vstavka(const Klyuch& k, Znachenie z) override;
    bool poisk(const Klyuch& k, Znachenie& vyhod) const override;
    RezultatUdaleniya udalenie(const Klyuch& k) override;
    size_t razmer() const override;
    void obhod_po_poryadku(const function<bool(const Klyuch&, Znachenie)>& obrabotchik) const override;

    // Статистика для отчёта Р3 (в ДЗ1 не используется — не мешает)
    size_t razmer_tablicy() const { return m_; }
    size_t chislo_nadgrobiy() const { return nadgrobiy_; }

    // Статистика проб по занятым ячейкам (для отчёта Р3).
    // Возвращает {среднее, максимум} число проб (включая успешную).
    pair<double, size_t> probe_stats() const;

private:
    static constexpr uint8_t PUSTO = 0, ZANYATO = 1, NADGROBIE = 2;

    HeshFunktsiya hesh_;
    size_t m_, kolichestvo_, nadgrobiy_;
    vector<Klyuch>     klyuchi_;
    vector<Znachenie>  znacheniya_;
    vector<uint8_t>    sostoyaniya_;

    static size_t sleduyushchaya_stepen_dvoyki(size_t x);
    size_t domashnyaya_pozitsiya(string_view k) const;
    size_t probirovanie(string_view k, bool dlya_vstavki, bool& naydeno) const;
    void pereshesti(size_t novyy_razmer);
};