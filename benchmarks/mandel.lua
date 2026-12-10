-- mandelbrot: per-pixel escape iteration (numeric hot loop)
local width = 1200
local height = 800
local sum = 0
local y = 0
while y < height do
  local ci = (2 * y / height - 1)
  local x = 0
  while x < width do
    local cr = (2 * x / width - 1.5)
    local zr, zi = 0, 0
    local zr2, zi2 = 0, 0
    local i = 0
    while i < 50 and zr2 + zi2 <= 4 do
      zi = 2 * zr * zi + ci
      zr = zr2 - zi2 + cr
      zr2 = zr * zr
      zi2 = zi * zi
      i = i + 1
    end
    sum = sum + i
    x = x + 1
  end
  y = y + 1
end
print(sum)
