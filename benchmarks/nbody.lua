-- nbody: N-body simulation (classic benchmarks-game workload)
local sqrt = math.sqrt

local function advance(nbody, bodies, dt)
  local i = 1
  while i <= nbody do
    local bi = bodies[i]
    local bix, biy, biz = bi.x, bi.y, bi.z
    local j = i + 1
    while j <= nbody do
      local bj = bodies[j]
      local bjx, bjy, bjz = bj.x, bj.y, bj.z
      local dx, dy, dz = bix - bjx, biy - bjy, biz - bjz
      local dist2 = dx*dx + dy*dy + dz*dz
      local mag = sqrt(dist2)
      local f = dt / (dist2 * mag)
      local bim, bjm = bi.mass, bj.mass
      bi.vx = bi.vx - dx * f * bjm
      bi.vy = bi.vy - dy * f * bjm
      bi.vz = bi.vz - dz * f * bjm
      bj.vx = bj.vx + dx * f * bim
      bj.vy = bj.vy + dy * f * bim
      bj.vz = bj.vz + dz * f * bim
      j = j + 1
    end
    bi.x = bi.x + dt * bi.vx
    bi.y = bi.y + dt * bi.vy
    bi.z = bi.z + dt * bi.vz
    i = i + 1
  end
end

local function energy(nbody, bodies)
  local e = 0
  local i = 1
  while i <= nbody do
    local bi = bodies[i]
    local vx, vy, vz, bim = bi.vx, bi.vy, bi.vz, bi.mass
    e = e + (0.5 * bim * (vx*vx + vy*vy + vz*vz))
    local j = i + 1
    while j <= nbody do
      local bj = bodies[j]
      local bjx, bjy, bjz = bj.x, bj.y, bj.z
      local dx, dy, dz = bi.x - bjx, bi.y - bjy, bi.z - bjz
      local dist = sqrt(dx*dx + dy*dy + dz*dz)
      e = e - (bim * bj.mass) / dist
      j = j + 1
    end
    i = i + 1
  end
  return e
end

local function offsetMomentum(b, nbody)
  local px, py, pz = 0, 0, 0
  local i = 1
  while i <= nbody do
    local bi = b[i]
    local bim = bi.mass
    px = px + bi.vx * bim
    py = py + bi.vy * bim
    pz = pz + bi.vz * bim
    i = i + 1
  end
  local b1 = b[1]
  b1.vx = -px / 39.47841760435743
  b1.vy = -py / 39.47841760435743
  b1.vz = -pz / 39.47841760435743
end

local bodies = {
  { x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, mass = 39.47841760435743 },
  { x = 4.8414314424647209e+00, y = -1.1603200446029253e+00,
    z = -1.0362204447112534e-01, vx = 0, vy = 0, vz = 0,
    mass = 9.5479193842432660e-04 },
  { x = 8.3433667182445799e+00, y = 4.1242179841316600e-01,
    z = -4.0351114301639449e-01, vx = 0, vy = 0, vz = 0,
    mass = 2.8588598066613081e-04 },
  { x = 1.2894369562131282e+01, y = -1.5111151400866545e+01,
    z = -2.2330757844629729e-02, vx = 0, vy = 0, vz = 0,
    mass = 4.3662440433515629e-05 },
  { x = 1.5379677241263901e+01, y = -2.5915040003898550e+01,
    z = 1.0370476364240627e-02, vx = 0, vy = 0, vz = 0,
    mass = 5.1513890204661145e-05 },
}

local N = 1000
local nbody = 5
offsetMomentum(bodies, nbody)
local e0 = energy(nbody, bodies)
local i = 1
while i <= N do
  advance(nbody, bodies, 0.01)
  i = i + 1
end
local e1 = energy(nbody, bodies)
print(string.format("%.9f", e0))
print(string.format("%.9f", e1))
