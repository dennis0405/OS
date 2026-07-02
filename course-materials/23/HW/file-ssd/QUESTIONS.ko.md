# 23강 HW - Flash-based SSDs (`ssd.py`)

출처: OSTEP Chapter 44, *Flash-based SSDs* 하단 Homework.

이 과제는 `ssd.py`로 log-structured FTL, direct-mapped FTL, garbage collection, workload skew가 erase/write/read cost와 write amplification에 어떤 영향을 주는지 실험하는 simulation 과제이다.

## 파일

- `README.md`: 공식 homework 설명
- `ssd.py`: SSD simulator
- `QUESTIONS.ko.md`: 문제 요약과 정답/해설

## 실행 예시

```bash
cd 23/HW/file-ssd
python3 ssd.py -T log -s 1 -n 10 -q
python3 ssd.py -T log -s 1 -n 10 -C -S
python3 ssd.py -T direct -s 1 -n 10 -C -S
python3 ssd.py -T log -n 1000 -G 5 -g 3 -S
python3 ssd.py -T log -n 1000 -K 80/20 -G 5 -g 3 -S
```

주요 flag:

- `-T`: FTL type (`log`, `direct`, `ideal`)
- `-s`: random seed
- `-n`: command count
- `-q`: quiz mode
- `-c`/`-C`: answer/state 출력
- `-S`: statistics 출력
- `-G`: high watermark for GC
- `-g`: low watermark for GC
- `-J`: GC trace 출력
- `-K`: workload skew
- `-k`: hot set size 또는 skew 관련 parameter

## 문제 1

log-structured SSD를 `-T log -s 1 -n 10 -q`로 실행하고 operation과 state 변화를 추론하라.

<details>
<summary>정답/해설</summary>

`python3 ssd.py -T log -s 1 -n 10 -C -S`로 확인한 logical command sequence:

```text
write(12,u)
write(32,M)
read(32) -> M
write(38,0)
write(36,e)
trim(36)
read(32) -> M
trim(32)
read(12) -> u
read(12) -> u
```

final FTL mapping은 `12:0`, `38:2`만 남는다. `36`과 `32`는 trim되어 invalid가 되었고, `12`와 `38`만 live page를 가진다.

통계:

- physical erase: 1
- physical write: 4
- physical read: 4
- logical write/read/trim: 4 / 4 / 2
- total time: 1200

log FTL은 write를 free page에 순차적으로 append하고 mapping table을 갱신한다. 같은 logical page를 다시 쓰거나 trim하면 old physical page는 invalid가 된다.

</details>

## 문제 2

seed 2에서 `-C`로 state를 확인하라. 어떤 page가 live로 남는가?

<details>
<summary>정답/해설</summary>

`python3 ssd.py -T log -s 2 -n 10 -C`의 logical command sequence:

```text
write(36,F)
write(29,9)
write(19,I)
trim(19)
write(22,g)
read(29) -> 9
read(22) -> g
write(28,e)
read(36) -> F
write(49,F)
```

final FTL mapping:

```text
22:3  28:4  29:1  36:0  49:5
```

`19`는 trim되어 mapping에서 사라지고, 이후 write된 logical pages만 live 상태로 남는다.

</details>

## 문제 3

read 비율을 `-r 20`으로 높이면 결과가 어떻게 달라지는가?

<details>
<summary>정답/해설</summary>

`python3 ssd.py -T log -s 1 -n 10 -r 20 -C -S`에서는 일부 read가 아직 쓰이지 않은 logical page를 대상으로 하므로 실패한다.

관찰값:

- logical read count: 4
- failed read: 2
- physical read: 2
- physical erase/write: 1 / 4
- total time: 1180

unwritten logical page read는 FTL mapping이 없기 때문에 실패하고 physical read까지 가지 않는다. 그래서 문제 1보다 logical read는 같아도 physical read와 total time이 조금 줄어든다.

</details>

## 문제 4

문제 1 workload에서 erase/program/read latency를 바탕으로 performance를 계산하라.

<details>
<summary>정답/해설</summary>

기본 latency는 erase 1000us, program/write 40us, read 10us이다. 문제 1의 log FTL 통계는 physical erase 1, write 4, read 4이므로:

```text
1 * 1000 + 4 * 40 + 4 * 10 = 1200 us
```

`-S` 출력의 total time 1200과 일치한다.

</details>

## 문제 5

같은 workload를 direct FTL과 비교하라.

<details>
<summary>정답/해설</summary>

`python3 ssd.py -T direct -s 1 -n 10 -C -S`의 관찰값:

- physical erase: 4
- physical write: 7
- physical read: 7
- total time: 4350

같은 workload의 log FTL은 total time 1200이고, ideal FTL은 total time 200이다. direct FTL은 page overwrite를 위해 erase-before-write 제약을 더 직접적으로 맞닥뜨리며, valid page copy와 erase가 많이 생긴다. log FTL은 append 방식이라 small random write에서는 훨씬 유리하다.

</details>

## 문제 6

큰 workload `-T log -n 1000`을 GC 없이 실행하면 어떤 일이 생기는가?

<details>
<summary>정답/해설</summary>

`python3 ssd.py -T log -n 1000 -C`에서는 device가 free page를 모두 소비한 뒤 write 실패가 반복된다. 관찰상 command 129 부근부터 `failure: device full`이 나타난다.

log FTL은 trim이나 overwrite로 invalid page가 생겨도 GC가 돌지 않으면 invalid page를 다시 free page로 회수하지 못한다. 따라서 logical address space에는 여유가 있어 보여도 physical flash 내부에서는 free page가 고갈된다.

</details>

## 문제 7

GC를 켜기 위해 high/low watermark를 조정하라. 어떤 값이 동작하는가?

<details>
<summary>정답/해설</summary>

예시로 `python3 ssd.py -T log -n 1000 -G 5 -g 3 -S`를 사용하면 write 실패 없이 완료된다.

관찰값:

- physical erase: 392
- physical write: 3892
- physical read: 3746
- logical write/read/trim: 3892 / 374 / 106
- total time: 585140

high watermark `-G`는 free block이 너무 적어졌을 때 GC를 시작하는 기준이고, low watermark `-g`는 GC가 회수한 뒤 목표로 하는 free block 수준이다. `-G 5 -g 3`은 이 작은 device에서 free space를 충분히 유지해 긴 workload가 끝까지 진행되게 만든다.

</details>

## 문제 8

`-J`로 GC trace를 보며 ideal/direct와 비교하라.

<details>
<summary>정답/해설</summary>

`python3 ssd.py -T log -n 1000 -G 5 -g 3 -J -S`의 summary 통계는 `-J` 없이 실행한 값과 같다. `-J`는 GC 동작을 보여주는 trace option이므로 workload 자체는 바꾸지 않는다.

비교값:

- ideal FTL: physical erase/write/read = 0 / 520 / 374, total time 24540
- direct FTL: physical erase/write/read = 520 / 4724 / 5048, total time 759440
- log FTL with GC: physical erase/write/read = 392 / 3892 / 3746, total time 585140

log FTL with GC는 direct보다 erase, write, read가 줄어 빨라지지만, ideal보다 훨씬 많은 internal copy와 erase를 수행한다. 이 차이가 GC에 의한 write amplification이다.

</details>

## 문제 9

skewed workload `-K 80/20`과 hot set parameter `-k 100`은 direct/log FTL 및 GC에 어떤 영향을 주는가?

<details>
<summary>정답/해설</summary>

관찰값:

- direct, `-K 80/20`: physical erase/write/read = 520 / 4735 / 5073, total time 760130
- log + GC, `-K 80/20 -G 5 -g 3`: physical erase/write/read = 74 / 704 / 564, total time 107800
- log + GC, `-K 80/20 -k 100 -G 5 -g 3`: physical erase/write/read = 114 / 1103 / 950, total time 167620

skew가 있으면 hot logical pages가 자주 overwrite되어 old physical pages가 빠르게 invalid가 된다. log FTL은 이런 invalid page가 많은 block을 GC victim으로 고르면 live data copy 비용이 작아져 큰 이득을 본다. 반면 direct FTL은 같은 block을 반복적으로 erase/program해야 하므로 skew만으로 비용이 크게 줄지 않는다.

`-k 100`에서는 hot set이 더 넓어져 invalid page가 한곳에 덜 집중된다. 그래서 log+GC의 erase/write/read가 `-K 80/20` 기본 실행보다 증가하고 total time도 107800에서 167620으로 올라간다.

</details>
