-- allocation churn: keep a bounded set alive, drop the rest
local keep = {}
for round = 1, 20 do
  for i = 1, 20000 do
    local t = {}
    t[1] = i
    t[2] = i + 1
    if i % 100 == 0 then
      keep[i / 100 + round * 200] = t
    end
  end
end
local n = 0
for k, v in pairs(keep) do n = n + 1 end
print("live", n)
