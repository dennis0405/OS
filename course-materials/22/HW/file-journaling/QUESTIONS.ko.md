# 22강 HW - Crash Consistency: FSCK (`fsck.py`)

출처: OSTEP Chapter 42, *Crash Consistency: FSCK and Journaling* 하단 Homework.

이 과제는 `fsck.py`로 일부 metadata가 손상된 file system image를 보고, 어떤 corruption이 발생했는지와 file-system checker가 어떻게 복구할 수 있는지 추론하는 simulation 과제이다.

## 파일

- `README.md`: 공식 homework 설명
- `fsck.py`: FSCK-style corruption simulator
- `QUESTIONS.ko.md`: 문제 요약과 정답/해설

## 실행 예시

```bash
cd 22/HW/file-journaling
python3 fsck.py -D -s 1 -c
python3 fsck.py -S 1 -c
python3 fsck.py -S 5 -c
python3 fsck.py -S 16 -c
```

주요 flag:

- `-D`: corruption 없이 random file system 생성
- `-s`: random file-system seed
- `-S`: corruption seed
- `-c`: answer 출력

## 문제 1

`-D`와 seeds 1, 2, 3을 사용해 corruption이 없는 file system을 생성하고, 어떤 file과 directory가 있는지 확인하라.

<details>
<summary>정답/해설</summary>

`-D`는 corruption 없이 정상 image를 만든다. 확인 결과:

- seed 1: files `['/a/r', '/a/w', '/g', '/m/m', '/m/e']`, directories `['/', '/m', '/a']`
- seed 2: files `['/c/o/q', '/c/o/u/q', '/c/o/u/e']`, directories `['/', '/c', '/c/o', '/c/o/u']`
- seed 3: files `['/f', '/x']`, directories `['/', '/r', '/r/s']`

FSCK 문제를 풀 때는 먼저 정상 상태에서 inode, directory entry, bitmap, reference count가 서로 어떻게 맞아야 하는지 기준을 잡는 것이 중요하다.

</details>

## 문제 2

corruption seed `-S 1`을 사용하라. 어떤 corruption이며 어떻게 고칠 수 있는가?

<details>
<summary>정답/해설</summary>

관찰 결과:

```text
CORRUPTION::INODE BITMAP corrupt bit 13
```

inode 13이 실제 inode table과 directory graph에서는 사용 중인데 inode bitmap에는 잘못 표시되었거나, 반대로 bitmap만 잘못된 상태이다. FSCK는 inode table과 directory traversal 결과를 기준으로 사용 중인 inode 집합을 재구성한 뒤 bitmap bit를 그에 맞게 고치면 된다.

</details>

## 문제 3

corruption seed `-S 3`, `-S 19`를 확인하라. reference count corruption은 어떻게 찾고 고치는가?

<details>
<summary>정답/해설</summary>

관찰 결과:

- `-S 3`: `CORRUPTION::INODE 15 refcnt increased`
- `-S 19`: `CORRUPTION::INODE 8 refcnt decreased`

해결 방법은 directory tree를 순회하면서 각 inode를 가리키는 directory entry 수를 다시 세는 것이다. regular file은 hard link 수가 곧 reference count이고, directory는 `.`/`..`와 child directory의 parent link 규칙까지 반영해야 한다. 계산한 값과 inode에 저장된 `refcnt`가 다르면 계산값으로 수정한다.

</details>

## 문제 4

corruption seed `-S 5`와 비슷한 directory entry name corruption을 확인하라. 이런 문제는 항상 고칠 수 있는가?

<details>
<summary>정답/해설</summary>

관찰 결과:

- `-S 5`: inode 8 directory의 entry `('s', 15)`가 다른 이름 `y`로 바뀜
- `-S 38`: inode 4 directory의 `..` entry 이름이 `b`로 바뀜
- `-S 642`: root directory의 entry `('g', 8)` 이름이 `w`로 바뀜

`.`와 `..`처럼 규칙이 명확한 entry는 이름 오류를 비교적 쉽게 찾고 고칠 수 있다. 하지만 일반 file name이 다른 valid-looking name으로 바뀐 경우에는 metadata만 보고 원래 이름을 항상 복원할 수 없다. 중복 이름, 부모/자식 관계 불일치, unreachable inode 같은 추가 단서가 있으면 복구 가능성이 높지만, 정보가 완전히 사라졌다면 FSCK는 정확한 원래 이름을 알 수 없다.

</details>

## 문제 5

corruption seed `-S 6`, `-S 13`은 어떤 corruption인가?

<details>
<summary>정답/해설</summary>

관찰 결과:

- `-S 6`: `CORRUPTION::INODE 12 orphan`
- `-S 13`: `CORRUPTION::INODE 10 orphan`

orphan inode는 allocated 상태이지만 root에서 시작한 directory traversal로 도달할 수 없는 inode이다. FSCK는 해당 inode가 실제 data block을 가지고 있고 일관성이 있으면 `lost+found` 같은 위치에 연결하거나, 의미 없는 inode라면 inode와 연결된 data block을 free할 수 있다. 어느 쪽이든 bitmap과 reference count를 함께 맞춰야 한다.

</details>

## 문제 6

corruption seed `-S 9`를 확인하라. inode type이 잘못되면 어떻게 판단하는가?

<details>
<summary>정답/해설</summary>

관찰 결과:

```text
CORRUPTION::INODE 13 was type file, now dir
```

file inode가 directory로 잘못 표시된 경우이다. 해당 inode가 가진 data block이 directory entry 형식인지, 다른 directory에서 어떤 방식으로 참조되는지, link count가 file/dir 규칙과 맞는지 확인해 type을 복원한다. data block이 일반 file contents처럼 보이고 directory structure 규칙을 만족하지 않으면 type을 file로 되돌리는 것이 맞다.

</details>

## 문제 7

corruption seed `-S 15`를 확인하라. root inode type corruption은 왜 쉽게 잡히는가?

<details>
<summary>정답/해설</summary>

관찰 결과:

```text
CORRUPTION::INODE 0 was type file, now dir
```

simulator 메시지는 원래 type과 현재 type이 바뀐 사실을 보여준다. root inode는 file system traversal의 시작점이며 반드시 directory여야 한다. root가 file로 보이거나, directory 필수 entry인 `.`와 `..` 규칙을 만족하지 않으면 file system 전체를 순회할 수 없으므로 FSCK가 우선적으로 검사해야 한다.

</details>

## 문제 8

corruption seed `-S 10`을 확인하라. directory entry가 unallocated inode를 가리키는 경우 어떻게 해야 하는가?

<details>
<summary>정답/해설</summary>

관찰 결과:

```text
CORRUPTION::INODE 4 with directory [('.', 4), ('..', 0)]:
  entry ('..', 0) altered to refer to unallocated inode (3)
```

directory entry가 bitmap상 free인 inode를 가리키면 명백한 dangling reference이다. `..`의 경우 부모 directory가 누구인지 directory tree 구조로 추론할 수 있으므로 올바른 parent inode로 되돌린다. 일반 entry라면 해당 entry를 제거하거나, inode table에 유효한 inode가 남아 있는지 확인해 bitmap을 복구해야 한다.

</details>

## 문제 9

corruption seed `-S 16`, `-S 20`을 확인하라. inode가 dead block을 가리키면 어떻게 고치는가?

<details>
<summary>정답/해설</summary>

관찰 결과:

- `-S 16`: `CORRUPTION::INODE 13 points to dead block 7`
- `-S 20`: `CORRUPTION::INODE 8 points to dead block 11`

inode pointer가 free/dead block을 가리키는 상황이다. FSCK는 block bitmap과 inode block pointers를 비교해 불일치를 찾는다. block contents가 유효하고 다른 inode와 충돌하지 않는다면 bitmap을 allocated로 수정할 수 있다. 반대로 block contents를 신뢰할 수 없거나 다른 inode와 충돌하면 해당 pointer를 제거하고 file을 truncate하거나 directory entry를 정리해야 한다.

</details>
