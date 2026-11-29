# A sheet of chosen frames of a film (a pair's mp4), to look at a motion without playing it:
#   python -I docs\recon\living\pair_sheet.py <film.mp4> <out.png> <frame numbers, e.g. 35,38,41,44,50,58> [columns]
import subprocess, sys

film, out, frames = sys.argv[1], sys.argv[2], [int(x) for x in sys.argv[3].split(',')]
columns = int(sys.argv[4]) if len(sys.argv) > 4 else 3
rows = (len(frames) + columns - 1) // columns
select = '+'.join('eq(n\\,%d)' % f for f in frames)
graph = "select='%s',scale=640:-1,tile=%dx%d" % (select, columns, rows)
subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', film, '-vf', graph, '-frames:v', '1', '-fps_mode', 'vfr', out], check=True)
print(out)
