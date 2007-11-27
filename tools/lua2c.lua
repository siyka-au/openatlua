--------------------------------------------------------------------------------
-- (c) Wavecom S.A., 2007
--------------------------------------------------------------------------------
-- Compile a lua source file into C source. see USAGE for details.
--------------------------------------------------------------------------------

USAGE = -- Help text, printed by option -h
[================================================[

Compile a lua source file or a luac bytecode file into a C source file
declaring a global const string, and a const int holding that string
length. The string can be run by a lua interpreter, e.g. luaW_lrun().

Usage: lua2c input_file [options]

Options:
   -o <filename>: output C file name.
   -n <name>:     name of the string global variable
   -l <name>:     name of the string length global variable
   -L <number>:   how many chars to print per line in the C file
   -C <filename>: lua compiler used to produce bytecode, if applicable
   -c / +c:       whether it is a lua source file to precompile
   -s / +s:       whether to strip debug info when precompiling
   -a / +a:       whether result shall be appenned to C file or overwrite it
   -v / +v:       whether to print out configuration
   -h:            print this help and exits

For options which are not set explicitly, sensible defaults are
guessed. Check them with -V in case of doubt.
]================================================]

-- Invocation that caused this to run. This will be saved in the
-- generated file comments, to help people scared by the meaningless
-- bunch of chars.
COMMAND = table.concat(arg,' ', -1, #arg)

FILE_PREFIX = -- What to put at the beginning of the file
[================================================[
/* This file contains a precompiled Lua chunk, and should not be 
 * edited manuallly. Edit the corresponding lua source file and 
 * regenerate it instead.  
 *
 * This file has been generated with:
 *
 * $ %s
 *
 */

#pragma warning(disable:4305) /* Obnoxious VC6 warning off. */

]================================================]

CHUNK_PREFIX = -- What to put before a string content
[================================================[
static const char  _%s[] = {
]================================================]

CHUNK_SUFFIX = -- What to put after a string content
[================================================[
  0 };
const char *%s = _%s;
const int %s = %i;

]================================================]


CONFIG_GLOBALS = -- Global variables set by parser_args()
   { "INPUT_FILENAME", "OUTPUT_FILENAME", "COMPILED_FILENAME",
     "VARNAME", "VARLENNAME","COMPILE", "STRIP", "APPEND",
      "COMPILER", "LINESIZE", "VERBOSE" }


--------------------------------------------------------------------------------
-- Parse arguments. After running this function, the following global
-- vars are set to sensible values:
-- INPUT_FILENAME, OUTPUT_FILENAME, COMPILED_FILENAME, VARNAME, VARLENNAME,
-- COMPILER, COMPILE, STRIP, APPEND, LINESIZE, VERBOSE.
--------------------------------------------------------------------------------
function parse_args()
   local i=1
   while i<=#arg do      
      local a = arg[i]; i=i+1
      --print("Parsing arg", a)
      local flag_dir, flag_name = a:match('^([-+])(%a*)$')
      if not flag_dir then
         if INPUT_FILENAME then 
            error "One one file name please, try option -h for help" 
         end

         local name, ext = a:match('^(.-)%.lua(c?)$')
         if not name then name=a end
         local alpha_name = name:gsub('[^%a]','_')
         
         -- by default, compile .lua file, don't compile .luac ones
         if COMPILE==nil then COMPILE = (ext=='') end
         INPUT_FILENAME    = a
         OUTPUT_FILENAME   = OUTPUT_FILENAME   or alpha_name..'.c'
         COMPILED_FILENAME = COMPILED_FILENAME or alpha_name..'.luac'
         VARNAME           = VARNAME           or alpha_name
         VARLENNAME        = VARLENNAME        or VARNAME.."_len"
      else
         --print("fd:", flag_dir, "fn:", flag_name)
         flag_dir = (flag_dir=='-') -- true for '-', false for '+'
         if     flag_name == 'o' then OUTPUT_FILENAME = arg[i]; i=i+1
         elseif flag_name == 'n' then VARNAME         = arg[i]; i=i+1
         elseif flag_name == 'l' then VARLENNAME      = arg[i]; i=i+1
         elseif flag_name == 'C' then COMPILER        = arg[i]; i=i+1
         elseif flag_name == 'v' then VERBOSE         = flag_dir
         elseif flag_name == 'a' then APPEND          = flag_dir
         elseif flag_name == 'c' then COMPILE         = flag_dir
         elseif flag_name == 's' then STRIP, COMPILE  = flag_dir, true
         elseif flag_name == 'L' then LINESIZE        = tonumber(arg[i]); i=i+1
         elseif flag_name == 'h' then print(USAGE); os.exit(0)          
         else   error ("Invalid option "..a..", try -h for help") end
      end
      LINESIZE = LINESIZE or 16
      COMPILER = COMPILER or 'luac51int.exe'
   end
end

--------------------------------------------------------------------------------
-- printf to file [output]
--------------------------------------------------------------------------------
function fprintf(output, ...) 
   return output:write (string.format (...)) 
end

--------------------------------------------------------------------------------
-- dump the binary content of [input] as a list of C integer in [0..255].
-- They're dumped as char litterals if they're printable ASCII, thus
-- letting identify strings in the resulting dump.
-- Ints are separated by commas, there are [LINE_SIZE] of them per line.
--------------------------------------------------------------------------------
function dump (input, output)
   local size = 0
   while true do
      output:write "\n  "
      for _ = 1, LINESIZE do
         local k = input:read (1) -- parse one byte at a time
         if k == nil then return size end -- end of loop
         size = size+1
         local n = k:byte()
         if n>=32 and n<=126 and k~='\\' and k~="'" 
         then fprintf (output, "'%s', ", k)    -- printable ASCII
         else fprintf (output, "%3u, ", n) end -- dump as an int
      end
   end
end

--------------------------------------------------------------------------------
-- Main function
--------------------------------------------------------------------------------
function main()
   local input, output

   parse_args()
   
   if VERBOSE then 
      for _, v in ipairs(CONFIG_GLOBALS) do print(v..":", _G[v]) end
   end

   if COMPILE then
      os.execute (string.format ("%s %s -o %s %s", 
                                 COMPILER, STRIP and "-s" or "", 
                                 COMPILED_FILENAME, INPUT_FILENAME))
      input = io.open(COMPILED_FILENAME, 'rb')
   else  
      input = io.open(INPUT_FILENAME, 'rb')
   end

   output = io.open (OUTPUT_FILENAME, APPEND and 'a+' or 'w')

   if not APPEND then fprintf (output, FILE_PREFIX, COMMAND) end

   -- Actual dump:
   fprintf (output, CHUNK_PREFIX, VARNAME)
   local size = dump (input, output)
   fprintf (output, CHUNK_SUFFIX, VARNAME, VARNAME, VARLENNAME, size)

   input:close()
   output:close()
end   

-- Run!
main()
