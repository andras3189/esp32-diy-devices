import math

MAX_VAL = 65535
N = 101  # 0–100 volume

lut = []
for i in range(N):
    v = (i / 100) ** 2
    val = int(v * MAX_VAL)
    lut.append(val)

print("static const uint16_t volumeLUT[101] = {")
for i, val in enumerate(lut):
    end = ", " if i < N-1 else ""
    print(f"    {val}{end}", end="\n" if (i+1)%10==0 else "")
print("};")
