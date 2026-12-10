-- spectralnorm: matrix power iteration
local function A(i, j)
  local ij = i + j - 1
  return 1.0 / ((i + j - 1) * (i + j - 2) + 2 * i)
end

local function dot(v, u, n)
  local s = 0
  local i = 1
  while i <= n do
    local x = v[i]
    local ui = 0
    local j = 1
    while j <= n do
      ui = ui + x * A(i, j)
      j = j + 1
    end
    u[i] = ui
    i = i + 1
  end
end

local function mult(v, u, n)
  dot(v, u, n)
end

local function norm(u, n)
  local s = 0
  local i = 1
  while i <= n do
    s = s + u[i] * u[i]
    i = i + 1
  end
  return math.sqrt(s)
end

local function plus(v, u, n)
  local i = 1
  while i <= n do
    u[i] = u[i] + v[i]
    i = i + 1
  end
end

local function multVv(v, u, n)
  local s = 0
  local i = 1
  while i <= n do
    s = s + v[i] * u[i]
    i = i + 1
  end
  return s
end

local function spectralnorm(n)
  local u = {}
  local v = {}
  local i = 1
  while i <= n do
    u[i] = 1
    v[i] = 0
    i = i + 1
  end
  local j = 1
  while j <= 10 do
    mult(v, u, n)
    mult(u, v, n)
    j = j + 1
  end
  local vBv = multVv(v, u, n)
  local vv = norm(v, n)
  return math.sqrt(vBv / vv)
end

local n = 300
print(string.format("%.9f", spectralnorm(n)))
