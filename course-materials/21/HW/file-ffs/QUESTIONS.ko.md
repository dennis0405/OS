# 21강 HW - Locality and FFS (`ffs.py`)

출처: OSTEP Chapter 41, *Locality and The Fast File System* 하단 Homework.

이 과제는 `ffs.py`로 cylinder group 기반 allocation을 실험하면서 large-file exception, directory spreading, contiguous allocation이 locality에 미치는 영향을 확인하는 simulation 과제이다.

## 파일

- `README.md`: 공식 homework 설명
- `ffs.py`: FFS allocation simulator
- `in.largefile`, `in.manyfiles`, `in.fragmented` 등: simulator input files
- `QUESTIONS.ko.md`: 문제 요약과 정답/해설

## 실행 예시

```bash
cd 21/HW/file-ffs
python3 ffs.py -f in.largefile -L 4 -T -c
python3 ffs.py -f in.largefile -L 30 -S -T -c
python3 ffs.py -f in.manyfiles -T -c
python3 ffs.py -f in.manyfiles -i 5 -A 2 -T -c
python3 ffs.py -f in.fragmented -v -C 2 -T -c
```

주요 flag:

- `-f`: input workload file
- `-L`: large-file exception threshold
- `-T`: filespan/dirspan statistics
- `-S`: file block address 출력
- `-i`: group당 inode 수
- `-A`: dir allocation policy
- `-C`: contiguous allocation policy
- `-c`: answer 출력

## 문제 1

`in.largefile`을 `-L 4`로 실행하라. large-file exception이 적용되면 layout이 어떻게 되는가?

<details>
<summary>정답/해설</summary>

`python3 ffs.py -f in.largefile -L 4 -T -c`에서 `/a`는 한 group에 몰리지 않고 여러 group으로 퍼진다. group 0에는 root directory와 `/a` 일부가 있고, 이후 group들에는 `/a`의 data block이 나누어 들어간다.

관찰값:

- `/a filespan`: 372
- `/` directory span: 373

`-L 4`는 large file이 한 group을 과도하게 독점하지 않게 하려는 예외 정책이다. 처음 몇 block은 inode가 있는 group 근처에 두지만, threshold를 넘으면 다음 group들로 분산해 다른 파일이 같은 group에서 locality를 얻을 여지를 남긴다.

</details>

## 문제 2

`in.largefile`을 `-L 30`으로 실행하라. `-L 4`와 비교했을 때 예상 layout과 실제 layout은 어떻게 다른가?

<details>
<summary>정답/해설</summary>

`python3 ffs.py -f in.largefile -L 30 -S -T -c`에서 `/a`의 처음 29개 data block은 group 0에 배치되고, 나머지 11개 block은 group 1에 배치된다.

관찰값:

- `/a` block address: 1부터 40까지 연속적으로 표시된다.
- `/a filespan`: 59
- `/` directory span: 60

`-L 30`은 large-file exception이 훨씬 늦게 발동하므로 `/a`가 더 연속적이고 가까운 layout을 갖는다. 단일 large file의 locality는 좋아지지만, 같은 group의 여유 공간을 더 많이 점유한다.

</details>

## 문제 3

`/a`의 filespan을 `-L 4`와 `-L 100`에서 비교하라.

<details>
<summary>정답/해설</summary>

관찰값은 다음과 같다.

- `-L 4`: `/a filespan = 372`
- `-L 100`: `/a filespan = 59`

`in.largefile`의 `/a`는 40 block file이다. `-L 100`에서는 file size가 threshold에 못 미치므로 large-file exception이 사실상 적용되지 않는다. 그래서 가능한 한 가까운 곳에 연속적으로 배치된다. 반면 `-L 4`는 빠르게 group을 건너뛰며 분산 배치하므로 filespan이 커진다.

</details>

## 문제 4

`in.manyfiles`의 기본 layout을 예측하고 확인하라.

<details>
<summary>정답/해설</summary>

`python3 ffs.py -f in.manyfiles -T -c`에서 root 아래 파일들은 주로 group 0에, `/j` 하위 파일들은 group 1에, `/t` 하위 파일들은 group 2에 배치된다.

관찰값:

- average filespan: 14.76
- `/` dirspan: 28
- `/j` dirspan: 20
- `/t` dirspan: 34
- average dirspan: 27.33

FFS는 directory subtree locality를 얻기 위해 서로 다른 directory를 서로 다른 group에 배치하고, 같은 directory의 children은 가능한 한 그 directory와 가까운 group에 둔다.

</details>

## 문제 5

`in.manyfiles`의 `dirspan`을 확인하라. 이 값은 무엇을 의미하는가?

<details>
<summary>정답/해설</summary>

`dirspan`은 directory inode/data와 그 directory 안의 children이 얼마나 넓은 address 범위에 퍼져 있는지를 보여준다. 값이 작을수록 해당 directory subtree를 탐색할 때 locality가 좋다.

기본 실행에서는 `/`, `/j`, `/t`가 서로 다른 group에 분산되지만, 각 directory의 내부 파일들은 비교적 가까운 곳에 모여 있다. 그래서 average dirspan이 27.33 정도로 유지된다.

</details>

## 문제 6

group당 inode 수를 `-i 5`로 줄이면 layout과 dirspan이 어떻게 바뀌는가?

<details>
<summary>정답/해설</summary>

`python3 ffs.py -f in.manyfiles -i 5 -T -c`에서 group당 inode가 부족해져 하나의 directory subtree가 여러 group으로 밀려난다.

관찰값:

- average filespan: 7.76
- `/` dirspan: 49
- `/j` dirspan: 116
- `/t` dirspan: 78
- average dirspan: 81.00

file 하나의 span은 우연히 작아질 수 있지만, directory 전체 관점에서는 관련 inode와 data가 여러 group에 흩어져 locality가 나빠진다.

</details>

## 문제 7

`-i 5 -A 2`로 실행하라. allocation policy가 dirspan을 어떻게 개선하는가?

<details>
<summary>정답/해설</summary>

`python3 ffs.py -f in.manyfiles -i 5 -A 2 -T -c`의 관찰값:

- average filespan: 7.68
- `/` dirspan: 49
- `/j` dirspan: 45
- `/t` dirspan: 51
- average dirspan: 48.33

`-A 2`는 새 directory를 배치할 때 충분한 여유가 있는 group pair를 고르도록 만든다. group당 inode 수가 작아도 directory와 children이 너무 멀리 흩어지는 것을 줄여 `-i 5` 단독 실행보다 dirspan이 크게 개선된다.

</details>

## 문제 8

`in.fragmented` workload를 실행하라. `/i`의 data layout은 왜 문제가 되는가?

<details>
<summary>정답/해설</summary>

`python3 ffs.py -f in.fragmented -v -T -c`는 작은 파일을 만들고 일부를 삭제한 뒤, 8 block 크기의 `/i`를 생성한다. 관찰된 group 0 data layout은 대략 다음과 같다.

```text
/-b-d-f-hi iii-------
```

관찰값:

- `/i filespan`: 21
- `/` dirspan: 22

`/i`는 앞쪽의 빈 hole과 뒤쪽의 연속 공간을 함께 사용한다. 공간 사용률은 높지만 큰 파일이 조각난 위치에 배치되므로 sequential read/write locality가 나빠진다.

</details>

## 문제 9

contiguous allocation option `-C n`을 사용하라. `-C 2`에서 layout은 어떻게 바뀌며, `n`을 키우면 어떤 trade-off가 생기는가?

<details>
<summary>정답/해설</summary>

`python3 ffs.py -f in.fragmented -v -C 2 -T -c`에서 `/i`는 작은 hole을 일부 건너뛰고 더 긴 연속 구간에 배치된다.

관찰된 layout:

```text
/-b-d-f-hi iiiiiii---
```

관찰값:

- `-C 2`: `/i filespan = 25`, `/` dirspan = 26
- `-C 4`: 이 workload에서는 `-C 2`와 같은 결과가 나왔다.

contiguous allocation은 조각난 작은 hole을 피하고 큰 파일의 sequential locality를 개선한다. 대신 당장 앞쪽에 빈 block이 있어도 조건을 만족하는 연속 공간을 찾아 더 멀리 배치할 수 있으므로 span이 커질 수 있다. `n`을 너무 크게 잡으면 외부 단편화가 심한 상황에서 allocation 실패나 공간 낭비가 늘어난다.

</details>
