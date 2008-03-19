OUTPUT_FILE   = '../oatlua/src_porting/luaw_core.c'
LUA_SRC_DIR   = "../oatlua/src_lua"
COMPILER      = "luac51int"
STRIP         = true 
LINE_SIZE     = 16
LUA_FILES     = { "strict", "scheduling", "channels", 
                  "tcp", "shell", "flash_read", "flash_write", 
                  "misc", "at", "print", "bearers", "rawflash" }
FILE_PREFIX = 
[================================================[
/* This file contains precompiled Lua chunks, and should not be 
 * edited. Edit the corresponding * Lua source files and 
 * regenerate instead.  
 */

#pragma warning(disable:4305) // Obnoxious VC6 warning off
]================================================]

FILE_SUFFIX = 
[================================================[
]================================================]

CHUNK_PREFIX = 
[================================================[
static const char  _%s[] = {
]================================================]

CHUNK_SUFFIX = 
[================================================[
  0 };
const char *LUAW_CHUNK_%s = _%s;
const int LUAW_CHUNKSIZE_%s = %i;

]================================================]

-- printf to file [output]
function fprintf(output, ...) 
   output:write (string.format (...)) 
end

-- dump the binary content of [input] as a list of C integer in [0..255].
-- Ints are separated by commas, there are [LINE_SIZE] of them per line.
function dump (input, output)
   local size = 0
   while true do
      output:write "\n  "
      for _ = 1, LINE_SIZE do
         local k = input:read (1)
         if k == nil then return size end
         size = size + 1
         local n = k:byte()
         if n>=32 and n<=126 and k~='\\' and k~="'" 
         then fprintf (output, "'%s', ", k)
         else fprintf (output, "%3u, ", n) end
      end
   end
end

function main()
   local output = io.open (OUTPUT_FILE, "w")
   output:write(FILE_PREFIX)
   for _, name in ipairs (LUA_FILES) do
      print("\t"..name)
      local src_file = LUA_SRC_DIR.."/"..name..".lua"
      local dst_file  = "tmp/"..name..".luac"
      -- Compile lua -> luac
      os.execute (string.format ("%s %s -o %s %s", 
                                 COMPILER, STRIP and "-s" or "", 
                                 dst_file, src_file))
      local input  = io.open (dst_file,  "rb")
      fprintf (output, CHUNK_PREFIX, name)
      local size = dump (input, output)
      fprintf (output, CHUNK_SUFFIX, name, name, name, size)
      input:close()
   end      
   output:write(FILE_SUFFIX)
   output:close()
end

print "Compiling WipLua Core..."
if STRIP then print "[Stripping debug info]" 
else print "[Including debug info]" end
main()
print "Done."