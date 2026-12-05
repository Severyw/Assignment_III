# Assignment III · Звіт про розслідування

## Середовище

- Компілятор і версія: clang 21.0.0
- Налагоджувач: lldb
- Команди збірки й перевірки:
```
c++ -std=c++17 -g -O0 -Wall -Wextra -pedantic main.cpp job.cpp planner.cpp report.cpp diagnostics.cpp -o print_queue
./print_queue busy --debug
c++ -std=c++17 -g -O0 -Wall -Wextra -pedantic tests.cpp job.cpp planner.cpp report.cpp diagnostics.cpp -o tests
./tests
```

## Дефекти

| № | Сценарій або назва тесту | Очікувано | Фактично до | Першопричина і виправлення | Результат після |
| --- | --- | --- | --- | --- | --- |
| 1 | boundary_check | All checks passed | FAIL: wrong boundary check | Першопричина:<br>job.cpp:valid_job:5: const bool valid_copies = job.copies >= 1 && job.copies < 50;<br>50 копій не валідуються, хоч повинні.<br>Виправлення:<br>Замінити `<` на `<=`. | All checks passed |
| 2 | buffer_overflow | All checks passed | FAIL: int overflow | report.cpp:summarize:23 Першопричина:<br>Спочатку int (int32_t напевно) множаться і виходять за межі, і вже після цього перетворються на int64_t<br>.Виправлення:<br>До множення перетворювати один з аргументів на int64_t. | All checks passed |
| 3 | test_duplex_work | All checks passed | FAIL: duplex requests occupy the wrong number of sheets | Першопричина:<br>job.cpp:required_sheets:10. Спочатку обчислюється total_pages *всіх* копій, а вже потім вираховується округлюється.<br>Виправлення:<br>Округлити сторінки однієї копії вгору після ділення на два, а вже тоді помножити на кількість копій. | All checks passed |
| 4 | test_prioritize, busy with UBSan | All checks passed<br>```Job 202 \| sheets=4 \| cost_micros=800000<br>Job 204 \| sheets=1 \| cost_micros=200000<br>Deferred: 201 203<br>Invalid:<br>Total sheets: 5<br>Remaining sheets: 3<br>Total cost (micro-UAH): 1000000``` | FAIL: prioritize error<br>```Job 201 \| sheets=6 \| cost_micros=1200000<br>Job 204 \| sheets=1 \| cost_micros=200000<br>Deferred: 203 202<br>Invalid:<br>Total sheets: 7<br>Remaining sheets: 1<br>Total cost (micro-UAH): 1400000``` | Першопричина:<br>planner.cpp:prioritize:25 Знак порівняння розвернутий не в ту сторону.<br>Виправлення:<br>Розвернути його. | All checks passed<br>```Job 202 \| sheets=4 \| cost_micros=800000<br>Job 204 \| sheets=1 \| cost_micros=200000<br>Deferred: 201 203<br>Invalid:<br>Total sheets: 5<br>Remaining sheets: 3<br>Total cost (micro-UAH): 1000000``` |

## Спостереження в налагоджувачі

Дефект №4:
- Вхідні дані й місце, де став помітним симптом:<br>Вхідні дані:<br>{{{201, 5, 1, false, Priority::normal},{202, 5, 1, false, Priority::urgent},{203, 3, 1, false, Priority::normal}}, 8, 1'000'000};<br>Місце, де став помітним симптом:<br>planner.cpp:make_plan prioritize дав неправильний порядок виконання.
- Точка зупинки та перехід між модулями: Точка зупинки: planner.cpp:49<br>Перехід між модулями: planner.cpp:make_plan -> planner.cpp:prioritize.
- Перше неправильне значення або рішення, очікуване і фактичне:<br>Перше неправильне значення:<br>після prioritize першим в списку йшов 201 id, хоча повинен був йти 202.
 
## Цільовий лог

- Один запис і гіпотеза, яку він перевіряє:
planner.cpp:49-53 Перевіряє правильність порядку prioritize. В нашому випадку - що 202 на позиції 0, а 201, 203 в порядку надходження.

- Назви тестів для `debug`, `info` і `off`
test_prioritize_log_debug, test_prioritize_log_info, test_prioritize_log_off

## Перевірка UBSan

- Команда запуску `./print_queue_ubsan bulk`	
- Повідомлення або місце зупинки в налагоджувачі, рядок і значення до виправлення: 
`report.cpp:23:64: runtime error: signed integer overflow: 3200 * 1000000 cannot be represented in type 'int'`

- Результат повторного запуску після виправлення 
```
Job 301 | sheets=3200 | cost_micros=3200000000
Job 302 | sheets=4 | cost_micros=4000000
Deferred:
Invalid:
Total sheets: 3204
Remaining sheets: 796
Total cost (micro-UAH): 3204000000
```

## Фінальна перевірка

- Команда, результат повного запуску тестів і код завершення

All checks passed

Process finished with exit code 0
