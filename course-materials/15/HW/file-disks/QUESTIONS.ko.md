# 15강 HW - Hard Disk Drives (`disk.py`)

출처: OSTEP Chapter 37, *Hard Disk Drives* 하단 Homework.

이 과제의 목적은 `disk.py`로 HDD의 seek, rotation, transfer 비용을 직접 계산해 보는 것이다. 핵심은 "가장 가까운 블록"이 항상 "가장 빨리 접근 가능한 블록"은 아니라는 점과, scheduling window가 성능과 starvation 사이의 trade-off를 만든다는 점이다.

## 파일

- `disk.py`: HDD 동작과 disk scheduling policy를 시뮬레이션하는 원본 프로그램. 760줄 정도라 Notion 본문에는 전문을 넣지 않는다.
- `disk-precise.py`: `Decimal` 기반의 실험 버전. 736줄 정도라 Notion 본문에는 전문을 넣지 않는다.
- `README.md`: 시뮬레이터 사용법과 예시 설명.

## 실행 예시

```bash
cd 15/HW/file-disks
python3 disk.py -a 10 -c
python3 disk.py -a 7,30,8 -p SSTF -c
python3 disk.py -a 10,11,12,13 -o 2 -c
python3 disk.py -a -1 -A 1000,-1,0 -p SATF -w 128 -c
```

자주 쓰는 flag:

- `-a`: 요청할 block 목록. 예: `-a 7,30,8`
- `-A`: random 요청 생성 방식. 예: `-A 5,-1,0`은 5개 요청을 0부터 최대 block까지 생성한다.
- `-s`: random seed
- `-S`: seek speed. 기본값은 `1`
- `-R`: rotation speed. 기본값은 `1`
- `-p`: scheduling policy. `FIFO`, `SSTF`, `SATF`, `BSATF`
- `-w`: scheduling window 크기
- `-o`: track skew offset
- `-z`: zone별 block 간 각도. 기본값은 `30,30,30`
- `-c`: 정답 계산 출력
- `-G`: graphical mode. 이 환경에서는 `tkinter`가 없으므로 사용하지 않는다.

기본 disk 모델:

- block은 기본적으로 outer/middle/inner 3개 track에 12개씩 배치된다.
- block `0-11`은 outer track, `12-23`은 middle track, `24-35`는 inner track이다.
- 기본 rotation speed는 1 degree/time unit이다.
- 기본 seek speed는 1 distance/time unit이고, track 간 거리는 40이므로 한 track 이동 seek는 40 time unit이다.
- 기본 sector 하나의 transfer time은 30 time unit이다.

## 문제 1

다음 요청 집합에 대해 seek time, rotation time, transfer time을 계산하라: `-a 0`, `-a 6`, `-a 30`, `-a 7,30,8`, `-a 10,11,12,13`.

<details>
<summary>정답/해설</summary>
	표기 형식은 `Seek/Rotate/Transfer/Total`이다.
	
	```text
	request          per-block result                              TOTALS
	-a 0             0: 0/165/30/195                               0/165/30/195
	-a 6             6: 0/345/30/375                               0/345/30/375
	-a 30            30: 80/265/30/375                             80/265/30/375
	-a 7,30,8        7: 0/15/30/45, 30: 80/220/30/330,
	                 8: 80/310/30/420                             160/545/90/795
	-a 10,11,12,13   10: 0/105/30/135, 11: 0/0/30/30,
	                 12: 40/320/30/390, 13: 0/0/30/30             40/425/120/585
	```
	
	`10,11`처럼 같은 track의 인접 block을 연속으로 읽으면 두 번째 block은 rotation wait 없이 바로 transfer된다. 반대로 `11`에서 `12`로 넘어갈 때는 track 이동 중 적절한 sector를 놓치기 때문에 큰 rotational delay가 생긴다.
</details>

## 문제 2

문제 1의 요청들을 그대로 사용하되 seek rate를 `-S 2`, `-S 4`, `-S 8`, `-S 10`, `-S 40`, `-S 0.1`로 바꿔 보라. 시간이 어떻게 변하는가?

<details>
<summary>정답/해설</summary>
	표기 형식은 `Seek/Rotate/Transfer/Total`이다.
	
	```text
	S=2
	  0:             0/165/30/195
	  6:             0/345/30/375
	  30:            40/305/30/375
	  7,30,8:        80/625/90/795
	  10,11,12,13:   20/445/120/585
	
	S=4
	  0:             0/165/30/195
	  6:             0/345/30/375
	  30:            20/325/30/375
	  7,30,8:        40/305/90/435
	  10,11,12,13:   10/455/120/585
	
	S=8
	  0:             0/165/30/195
	  6:             0/345/30/375
	  30:            10/335/30/375
	  7,30,8:        20/325/90/435
	  10,11,12,13:   5/460/120/585
	
	S=10
	  0:             0/165/30/195
	  6:             0/345/30/375
	  30:            8/337/30/375
	  7,30,8:        16/329/90/435
	  10,11,12,13:   4/461/120/585
	
	S=40
	  0:             0/165/30/195
	  6:             0/345/30/375
	  30:            2/343/30/375
	  7,30,8:        4/341/90/435
	  10,11,12,13:   1/464/120/585
	
	S=0.1
	  0:             0/165/30/195
	  6:             0/345/30/375
	  30:            801/264/30/1095
	  7,30,8:        1602/543/90/2235
	  10,11,12,13:   401/424/120/945
	```
	
	seek가 빨라져도 total이 항상 줄지는 않는다. 같은 도착 지점을 기다리는 상황에서는 줄어든 seek 시간이 rotation wait로 옮겨갈 수 있다. `S=0.1`처럼 seek가 매우 느리면 seek 자체가 지배적 비용이 되어 total이 크게 증가한다.
</details>

## 문제 3

문제 1의 요청들을 그대로 사용하되 rotation rate를 `-R 0.1`, `-R 0.5`, `-R 0.01`로 바꿔 보라. 시간이 어떻게 변하는가?

<details>
<summary>정답/해설</summary>
	표기 형식은 `Seek/Rotate/Transfer/Total`이다.
	
	```text
	R=0.1
	  0:             0/1650/300/1950
	  6:             0/3449/301/3750
	  30:            80/3369/301/3750
	  7,30,8:        160/3289/900/4349
	  10,11,12,13:   40/4610/1200/5850
	
	R=0.5
	  0:             0/330/60/390
	  6:             0/690/60/750
	  30:            80/610/60/750
	  7,30,8:        160/1250/180/1590
	  10,11,12,13:   40/890/240/1170
	
	R=0.01
	  0:             0/16500/3000/19500
	  6:             0/34500/3001/37501
	  30:            80/34420/3001/37501
	  7,30,8:        160/34340/9000/43500
	  10,11,12,13:   40/46460/12001/58501
	```
	
	rotation speed가 느려지면 rotational delay와 transfer time이 거의 비례해서 커진다. seek time은 `-R`의 직접 영향을 받지 않는다.
</details>

## 문제 4

FIFO는 항상 최선이 아니다. 요청 stream `-a 7,30,8`에서는 어떤 순서로 처리하는 것이 좋은가? 이 workload에 SSTF scheduler(`-p SSTF`)를 적용하면 각 요청의 seek, rotation, transfer time은 얼마인가?

<details>
<summary>정답/해설</summary>
	FIFO는 `7 -> 30 -> 8` 순서로 처리하고 total은 `795`이다.
	
	SSTF는 현재 head가 있는 outer track에서 가까운 `7`을 처리한 뒤, 같은 track의 `8`을 먼저 처리하고, 마지막에 inner track의 `30`을 처리한다.
	
	```text
	FIFO order: 7 -> 30 -> 8
	  7:  0/15/30/45
	  30: 80/220/30/330
	  8:  80/310/30/420
	  TOTALS: 160/545/90/795
	
	SSTF order: 7 -> 8 -> 30
	  7:  0/15/30/45
	  8:  0/0/30/30
	  30: 80/190/30/300
	  TOTALS: 80/205/90/375
	```
	
	SSTF는 seek 이동을 한 번 줄이고, `7`과 `8`을 연속 transfer할 수 있어 크게 빨라진다.
</details>

## 문제 5

이번에는 SATF scheduler(`-p SATF`)를 사용하라. `-a 7,30,8` workload에서 차이가 있는가? SATF가 SSTF보다 나은 요청 집합을 찾아라. 일반적으로 SATF는 언제 SSTF보다 좋은가?

<details>
<summary>정답/해설</summary>
	`-a 7,30,8`에서는 SSTF와 SATF 모두 `7 -> 8 -> 30`을 선택하므로 차이가 없다. 둘 다 total `375`이다.
	
	SATF가 SSTF보다 나은 간단한 예시는 `-a 0,20`이다.
	
	```text
	SSTF order: 0 -> 20
	  0:  0/165/30/195
	  20: 40/170/30/240
	  TOTALS: 40/335/60/435
	
	SATF order: 20 -> 0
	  20: 40/5/30/75
	  0:  40/50/30/120
	  TOTALS: 80/55/60/195
	```
	
	SSTF는 seek 거리만 보고 같은 track의 `0`을 먼저 고른다. SATF는 seek 이후의 disk 회전 위치까지 고려하므로, middle track의 `20`이 훨씬 빨리 읽힌다는 점을 이용한다. 따라서 rotational delay가 큰 비중을 차지하거나, seek 중 회전으로 "마침 도착 가능한" block이 있을 때 SATF가 SSTF보다 좋다.
</details>

## 문제 6

요청 stream `-a 10,11,12,13`을 실행해 보라. 무엇이 좋지 않은가? track skew(`-o skew`)를 추가해 이 문제를 완화하라. 기본 seek rate에서 성능을 최대화하는 skew는 얼마인가? `-S 2`, `-S 4`에서는 어떤가? 일반적으로 skew를 계산하는 공식을 쓸 수 있는가?

<details>
<summary>정답/해설</summary>
	문제는 track 경계를 넘는 `11 -> 12`에서 발생한다. `10`과 `11`은 outer track에서 연속으로 바로 읽지만, `12`는 middle track의 첫 block이다. seek하는 동안 disk가 회전해 이미 `12`의 시작 지점을 지나쳐 버리면 거의 한 바퀴를 더 기다린다.
	
	기본값 `-S 1`에서 skew가 없으면:
	
	```text
	-o 0
	  10: 0/105/30/135
	  11: 0/0/30/30
	  12: 40/320/30/390
	  13: 0/0/30/30
	  TOTALS: 40/425/120/585
	```
	
	기본 seek rate에서 최선은 `-o 2`이다.
	
	```text
	-S 1 -o 2
	  10: 0/105/30/135
	  11: 0/0/30/30
	  12: 40/20/30/90
	  13: 0/0/30/30
	  TOTALS: 40/125/120/285
	```
	
	seek rate별 최선:
	
	```text
	S=1: best -o 2, TOTALS 40/125/120/285
	S=2: best -o 1, TOTALS 20/115/120/255
	S=4: best -o 1, TOTALS 10/125/120/255
	```
	
	대략적인 공식은 다음과 같다.
	
	```text
	skew_blocks = ceil(one_track_seek_time / sector_transfer_time)
	one_track_seek_time = track_width / seek_speed
	sector_transfer_time = sector_angle / rotate_speed
	```
	
	기본값에서는 `ceil(40 / 30) = 2`라서 `-o 2`가 맞다. `S=2`에서는 `ceil(20 / 30) = 1`, `S=4`에서는 `ceil(10 / 30) = 1`이다.
</details>

## 문제 7

zone마다 density가 다른 disk를 지정하라. 예를 들어 `-z 10,20,30`은 outer, middle, inner track의 block 간 각도 차이를 각각 10, 20, 30도로 지정한다. random 요청을 실행하고 seek, rotation, transfer time을 계산하라. seed를 바꿔 보라. outer, middle, inner track의 bandwidth는 얼마인가?

<details>
<summary>정답/해설</summary>
	`-z 10,20,30`에서는 outer track의 sector가 더 촘촘하므로 transfer time이 짧다.
	
	- outer track: 10 degree/block, transfer 10 time units, bandwidth `1/10 = 0.1` sectors/time unit
	- middle track: 20 degree/block, transfer 20 time units, bandwidth `1/20 = 0.05` sectors/time unit
	- inner track: 30 degree/block, transfer 30 time units, bandwidth `1/30 ~= 0.033` sectors/time unit
	
	재현 가능한 random 예시:
	
	```text
	-z 10,20,30 -a -1 -A 5,-1,0 -s 0
	  requests: 45, 40, 22, 13, 27
	  TOTALS: 80/1025/70/1175
	
	-z 10,20,30 -a -1 -A 5,-1,0 -s 1
	  requests: 7, 45, 41, 13, 26
	  TOTALS: 80/1015/70/1165
	
	-z 10,20,30 -a -1 -A 5,-1,0 -s 2
	  requests: 51, 51, 3, 4, 45
	  TOTALS: 120/530/80/730
	
	-z 10,20,30 -a -1 -A 5,-1,0 -s 3
	  requests: 12, 29, 19, 32, 33
	  TOTALS: 0/825/50/875
	```
	
	transfer total은 요청들이 어느 zone에 걸렸는지에 따라 달라진다. outer track 요청은 한 block당 10, middle track 요청은 20, inner track 요청은 30 time units를 transfer에 사용한다.
</details>

## 문제 8

scheduling window는 disk가 한 번에 볼 수 있는 요청 수를 정한다. random workload를 만들고 SATF scheduler에서 window를 `1`부터 요청 수까지 늘려 보라. 성능을 최대화하려면 window가 얼마나 커야 하는가? window가 `1`이면 policy가 중요한가?

<details>
<summary>정답/해설</summary>
	아래는 `-A 1000,-1,0 -p SATF`에서 window를 바꾼 결과다. 값은 total time이다.
	
	```text
	seed 0
	  w=1: 220125
	  w=2: 149565
	  w=4: 100965
	  w=8: 69315
	  w=16: 52395
	  w=32: 41955
	  w=64: 37635
	  w=128: 36195
	  w=256: 35475
	  w=512: 35475
	  w=1000: 35475
	
	seed 1
	  w=1: 219195
	  w=2: 148995
	  w=4: 102315
	  w=8: 69255
	  w=16: 53655
	  w=32: 44655
	  w=64: 38985
	  w=128: 35835
	  w=256: 35835
	  w=512: 35835
	  w=1000: 35835
	
	seed 2
	  w=1: 229815
	  w=2: 149655
	  w=4: 101775
	  w=8: 72975
	  w=16: 52605
	  w=32: 42165
	  w=64: 36645
	  w=128: 35565
	  w=256: 35475
	  w=512: 35475
	  w=1000: 35475
	```
	
	이 실험에서는 window가 `128-256` 정도가 되면 full window와 거의 같거나 완전히 같아진다. window가 `1`이면 scheduler가 매 순간 하나의 요청만 볼 수 있으므로 FIFO, SSTF, SATF 중 무엇을 쓰든 선택지가 하나뿐이다. 따라서 policy 차이가 사실상 사라진다.
</details>

## 문제 9

SATF policy에서 특정 요청이 starvation될 수 있는 요청 sequence를 만들어 보라. 같은 sequence를 bounded SATF(BSATF)로 실행하면 어떻게 되는가? BSATF는 scheduling window를 지정하고, 현재 window의 모든 요청이 처리된 뒤에야 다음 window로 넘어간다. 이것이 starvation을 해결하는가? SATF와 비교하면 성능은 어떤가?

<details>
<summary>정답/해설</summary>
	예시 sequence:
	
	```bash
	python3 disk.py -a 30,7 -l 8,9,10,11,0,1,2,3,4,5,6,7,8,9 -p SATF -c
	```
	
	초기 queue에 먼 요청 `30`을 넣어두고, 이후에는 head 근처에서 싸게 처리되는 요청을 계속 추가한다. 유한한 late request 목록이므로 실제로 영원히 굶지는 않지만, late request가 계속 들어온다고 생각하면 `30`은 계속 밀릴 수 있다.
	
	```text
	SATF order:
	  7 -> 8 -> 9 -> 10 -> 11 -> 0 -> 1 -> 2 -> 3 -> 4 -> 5 -> 6 -> 7 -> 8 -> 9 -> 30
	  TOTALS: 80/175/480/735
	```
	
	BSATF with `-w 4`:
	
	```bash
	python3 disk.py -a 30,7 -l 8,9,10,11,0,1,2,3,4,5,6,7,8,9 -p BSATF -w 4 -c
	```
	
	```text
	BSATF order:
	  7 -> 8 -> 9 -> 30 -> 10 -> 11 -> 0 -> 1 -> 2 -> 3 -> 4 -> 5 -> 6 -> 7 -> 8 -> 9
	  TOTALS: 160/185/480/825
	```
	
	BSATF는 window 안의 오래된 요청을 반드시 처리하게 만들어 starvation을 완화한다. 대신 전역적으로 가장 싼 요청만 계속 고르는 SATF보다 total time은 증가한다. 일반적으로 disk scheduler는 SATF 같은 성능 최적화와 bounded window/aging 같은 공정성 장치를 함께 써서 throughput과 starvation avoidance 사이를 조절해야 한다.
</details>

## 문제 10

지금까지 본 scheduling policy는 모두 greedy하다. 즉, 다음에 가장 좋아 보이는 선택을 할 뿐 전체 최적 순서를 보지는 않는다. greedy가 최적이 아닌 요청 집합을 찾아라.

<details>
<summary>정답/해설</summary>
	작은 반례는 `-a 0,1,14`이다. SATF는 매 순간 가장 접근 시간이 짧아 보이는 순서를 고르므로 `0 -> 1 -> 14`를 선택한다.
	
	```text
	SATF order: 0 -> 1 -> 14
	  0:  0/165/30/195
	  1:  0/0/30/30
	  14: 40/320/30/390
	  TOTALS: 40/485/90/615
	```
	
	하지만 모든 순서를 비교하면 `14 -> 0 -> 1`이 더 좋다.
	
	```text
	optimal order: 14 -> 0 -> 1
	  14: 40/185/30/255
	  0:  40/230/30/300
	  1:  0/0/30/30
	  TOTALS: 80/415/90/585
	```
	
	최적 순서는 seek를 한 번 더 하지만 rotational delay를 더 크게 줄인다. SATF는 현재 시점의 최소 접근 시간만 보므로 이런 전역 trade-off를 놓칠 수 있다.
</details>

## 핵심 요약

- HDD 비용은 seek, rotation, transfer의 합이다.
- 빠른 seek가 항상 total을 줄이는 것은 아니다. 줄어든 seek가 rotation wait로 옮겨갈 수 있다.
- SATF는 SSTF보다 현실적인 기준이다. seek뿐 아니라 회전 위치와 transfer 시간까지 본다.
- track skew는 sequential access가 track 경계를 넘을 때 한 바퀴를 놓치는 문제를 줄인다.
- scheduling window가 커질수록 SATF 성능이 좋아지지만, full window에 가까워질수록 오래된 요청 starvation 위험도 커진다.
- BSATF는 starvation을 줄이지만 일부 성능을 포기한다.
- greedy scheduling은 항상 전역 최적이 아니다.
