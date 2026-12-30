# Lab-3

## Kequirements
C++17

## Run
#### Обычная классификация (базовое расстояние, 3 способа выбора)
- solution.exe --method sort   input.txt output.txt
- solution.exe --method heap   input.txt output.txt
- solution.exe --method select input.txt output.txt

#### Повышенный уровень: нормированные метрики
- solution.exe --method sort --metric jaccard input.txt output_jacc.txt
- solution.exe --method sort --metric cosine  input.txt output_cos.txt

#### Повышенный уровень: матрица ошибок (LOO, k = 1,3,5,7,9)
- solution.exe --method sort --eval input.txt

#### Замер (7 повторов, медиана + IQR, k = 10 и k = n/10)
- python bench.py

#### Прогон на персональном входе (статистика словаря в stderr)
- solution.exe --method sort personal.in personal.out 2> personal.stderr

#### Генерация тестовых входов (seed 43342)
- python gen_all.py
#### или вручную:
- python gen.py 2000 43342 --queries 20 --k 10  > bench_2000.in
- python gen.py 2000 43342 --queries 20 --k 200 > bench_k_2000.in

  - `--method sort` — метод обработки сортирует все n кандидатов, берёт первые k
  - `--method heap` — метод обработки с помощью heap.h держит max-кучу из k лучших, проходит n кандидатов
  - `--method select` — находит k наименьших через quickselect, потом сортирует их
  - `--metric jaccard` — расстояние Жаккара: 1 − |A∩B| / |A∪B| на множествах уникальных слов. Нормирует на длину объединения, устраняет смещение к коротким письмам.
  - `--metric cosine` — косинусное расстояние: 1 − (a·b)/(|a|·|b|) на частотах слов (векторы (id, freq)). Тоже нормированное.
  - `input.txt` — входной файл
  - `output.txt` — Выходной файл


## Example
`solution.exe --method sort   input.txt output.txt `
