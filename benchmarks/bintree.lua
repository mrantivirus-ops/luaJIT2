-- binarytrees: allocation-heavy tree construction and traversal
local function bottomUpTree(depth)
  if depth > 0 then
    depth = depth - 1
    local t = {}
    t[1] = bottomUpTree(depth)
    t[2] = bottomUpTree(depth)
    return t
  end
  return {}
end

local function itemCheck(tree)
  if tree[1] ~= nil then
    return 1 + itemCheck(tree[1]) + itemCheck(tree[2])
  end
  return 1
end

local N = 16
local minDepth = 4
local maxDepth = N
local stretchDepth = maxDepth + 1
local stretchTree = bottomUpTree(stretchDepth)
print(string.format("stretch tree of depth %d\t check: %d",
                    stretchDepth, itemCheck(stretchTree)))
local longLivedTree = bottomUpTree(maxDepth)
local depth = minDepth
while depth <= maxDepth do
  local iterations = 2 ^ (maxDepth - depth + minDepth)
  local check = 0
  local i = 1
  while i <= iterations do
    local t = bottomUpTree(depth)
    check = check + itemCheck(t)
    i = i + 1
  end
  print(string.format("%d\t trees of depth %d\t check: %d",
                      iterations, depth, check))
  depth = depth + 2
end
print(string.format("long lived tree of depth %d\t check: %d",
                    maxDepth, itemCheck(longLivedTree)))
