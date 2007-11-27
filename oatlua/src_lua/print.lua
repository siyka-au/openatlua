print_indent=nil
function p(...)
   local cache = { }
   local f = string.format
   local c = wip.shell.channel
   local indent_level = 0
   local function aux(x)
      local  t=type(x)
      if     t=="string"  then c:write((f("%q",x):gsub("\n","n\r\n")))
      elseif t=="boolean" then c:write(x and "true" or "false")
      elseif t=="number"  then c:write(f("%i",x))
      elseif t=="table"   then
         if cache[x] then c:write(tostring(table)) else
            cache[x] = true
            indent_level = indent_level+1
            if print_indent and next (x, next(x)) then
               c:write("{\r\n", string.rep(" ", print_indent * indent_level))
               else c:write "{ " end

            local k, i = nil, 0
            while true do
               k = next(x, k)               
               if k==i+1 then i=k -- implicit array idx
               elseif type(k)=="string" and k:match"^[%a_][%w_]*$" -- keyword key
               then c:write(k, " = ")
               elseif k==nil then c:write" }"; break 
               else c:write("["); aux(k); c:write("] = ") end -- generic key
               aux(x[k])
               if next(x, k)~=nil then 
                  if print_indent then 
                     c:write(",\r\n", string.rep(" ", print_indent * indent_level))
                  else c:write(", ") end
               end
            end            
            indent_level = indent_level-1
            cache[x] = false
         end
      else c:write(tostring(x)) end
   end
   for _, x in ipairs{...} do aux(x); c:write "\t" end
   c:write "\r\n"
end

wip.shell.print=p