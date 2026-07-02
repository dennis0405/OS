# 20강 HW - File System Implementation (`vsfs.py`)

출처: OSTEP Chapter 40, *File System Implementation* 하단 Homework.

이 과제는 `vsfs.py`를 이용해 아주 작은 UNIX-like file system의 inode bitmap, data bitmap, inode table, directory data block이 operation마다 어떻게 바뀌는지 추론하는 simulation 과제이다.

## 파일

- `README.md`: 공식 homework 설명
- `vsfs.py`: very simple file system simulator
- `QUESTIONS.ko.md`: 문제 요약과 정답/해설

## 실행 예시

```bash
cd 20/HW/file-implementation
python3 vsfs.py -s 17
python3 vsfs.py -s 17 -c
python3 vsfs.py -s 21 -r
python3 vsfs.py -s 1 -d 2 -n 30 -c -p
python3 vsfs.py -s 1 -i 4 -n 30 -c -p
```

주요 flag:

- `-s`: random seed
- `-c`: answer 출력
- `-r`: reverse mode. 상태 변화가 주어지고 operation을 맞힌다.
- `-i`: inode 개수
- `-d`: data block 개수
- `-n`: operation 개수
- `-p`: final file system tree 출력

## 문제 1

seeds 17, 18, 19, 20을 실행하고 각 state transition이 어떤 system call에 해당하는지 추론하라.

<details>
<summary>정답/해설</summary>

`-c`로 확인한 대표 operation sequence는 다음과 같다.

```text
seed 17:
mkdir("/u");
creat("/a");
unlink("/a");
mkdir("/z");
mkdir("/s");
creat("/z/x");
link("/z/x", "/u/b");
unlink("/u/b");
write append to "/z/x";
creat("/u/b");

seed 18:
mkdir("/f");
creat("/s");
mkdir("/h");
write append to "/s";
creat("/f/o");
creat("/c");
unlink("/c");
write append to "/f/o";
unlink("/s");
unlink("/f/o");

seed 19:
creat("/k");
creat("/g");
write append to "/k";
link("/k", "/b");
link("/b", "/t");
unlink("/k");
mkdir("/r");
mkdir("/p");
mkdir("/r/d");
link("/g", "/s");

seed 20:
creat("/x");
write append to "/x";
creat("/k");
creat("/y");
unlink("/x");
unlink("/y");
unlink("/k");
creat("/p");
write append to "/p";
link("/p", "/s");
```

추론할 때는 다음 변화를 보면 된다. `creat`는 inode 하나를 할당하지만 data block은 아직 할당하지 않는다. `mkdir`는 directory inode와 directory data block을 함께 할당한다. file에 append write를 처음 수행하면 data block이 새로 할당된다. `link`는 새 inode나 data block을 만들지 않고 target inode의 reference count만 증가시킨다. `unlink`는 directory entry를 제거하고, reference count가 0이 되면 inode와 data block을 free한다.

</details>

## 문제 2

seeds 21, 22, 23, 24를 `-r` option과 함께 실행해 operation을 역추론하고, simulator의 allocation policy를 설명하라.

<details>
<summary>정답/해설</summary>

`-c`로 확인한 sequence는 다음과 같다.

```text
seed 21:
mkdir("/o");
creat("/b");
creat("/o/q");
write append to "/b";
write append to "/o/q";
creat("/o/j");
unlink("/b");
write append to "/o/j";
creat("/o/x");
mkdir("/o/t");

seed 22:
creat("/z");
write append to "/z";
unlink("/z");
creat("/y");
link("/y", "/s");
creat("/e");
creat("/u");
creat("/q");
write append to "/q";
mkdir("/d");

seed 23:
mkdir("/c");
creat("/c/t");
unlink("/c/t");
creat("/c/q");
creat("/c/j");
link("/c/q", "/c/h");
unlink("/c/h");
link("/c/q", "/r");
write append to "/c/q";
creat("/g");

seed 24:
mkdir("/z");
creat("/z/t");
creat("/z/z");
write append to "/z/z";
creat("/y");
write append to "/y";
write append to "/z/t";
link("/y", "/x");
unlink("/x");
mkdir("/z/w");
```

simulator는 보통 가장 낮은 번호의 free inode와 free data block을 먼저 선택한다. 따라서 삭제로 작은 번호가 비면 이후 생성이 그 번호를 재사용한다. directory 생성은 inode와 data block을 동시에 소비하고, file 생성은 inode만 소비하며, file에 첫 data write가 발생할 때 data block이 붙는다.

</details>

## 문제 3

data block 수를 2개 정도로 줄이고 많은 request를 실행하라. 어떤 file이나 operation이 실패하는가?

<details>
<summary>정답/해설</summary>

예를 들어 다음 명령은 첫 `mkdir`부터 data block 부족으로 멈춘다.

```bash
python3 vsfs.py -s 1 -d 2 -n 30 -c -p
```

root directory가 이미 data block 하나를 사용하므로, data block을 2개만 두면 남는 block은 1개뿐이다. 따라서 한 번의 `mkdir` 또는 file의 첫 write가 성공하면 이후 data block이 필요한 operation은 실패한다.

- 성공 가능: 빈 regular file 생성, hard link 생성, unlink로 data block을 free하는 작업
- 실패 가능: `mkdir`, 비어 있는 file에 대한 첫 append/write, directory entry를 담을 공간이 필요한 작업

최종적으로 data block exhaustion은 inode가 남아 있어도 file contents나 directory contents를 담을 수 없게 만든다.

</details>

## 문제 4

inode 수를 아주 작게 줄이고 많은 request를 실행하라. 어떤 operation이 성공하고 실패하는가?

<details>
<summary>정답/해설</summary>

예시:

```bash
python3 vsfs.py -s 1 -i 4 -n 30 -c -p
```

관찰된 흐름은 `mkdir("/n")`, `creat("/w")`, `unlink("/w")`, `creat("/n/x")`, `write("/n/x")`, `creat("/m")` 이후 inode 부족으로 중단된다.

inode가 부족하면 새 inode가 필요한 `creat`와 `mkdir`가 실패한다. 반면 이미 존재하는 file에 data block을 붙이는 write는 inode를 새로 쓰지 않으므로 data block이 남아 있으면 성공할 수 있다. hard link도 새 inode를 만들지 않고 reference count만 늘리기 때문에 성공 가능하다. `unlink`는 reference count가 0이 되는 순간 inode를 free하여 이후 생성 작업을 다시 가능하게 만든다.

</details>
