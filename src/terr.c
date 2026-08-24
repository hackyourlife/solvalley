#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <GL/gl.h>
#include <GL/glext.h>

#include "types.h"
#include "gx.h"
#include "mtx.h"
#include "terr.h"
#include "utils.h"

typedef struct {
	u16	bfType;
	u32	bfSize;
	u32	bfReserved;
	u32	bfOffBits;
	u32	biSize;
	u32	biWidth;
	u32	biHeight;
	u16	biPlanes;
	u16	biBitCount;
	u32	biCompression;
	u32	biSizeImage;
	u32	biXPelsPerMeter;
	u32	biYPelsPerMeter;
	u32	biClrUsed;
	u32	biClrImportant;
} __attribute__((packed, aligned(1))) BMP;

static bool TERRParseChan(TERR* terr);
static bool TERRParseData(TERR* terr);
static bool TERRInitGPU(TERR* terr);

extern const char terr_vert[];
extern const char terr_frag[];
extern const char terr_tesc[];
extern const char terr_tese[];

#ifdef NDEBUG
#define	GL_ERROR()
#else
#define	GL_ERROR()	check_error(__FILE__, __LINE__)

void check_error(const char* filename, unsigned int line);
#endif

TERR* TERROpen(const char* filename)
{
	struct stat st;
	if(stat(filename, &st) == -1) {
		printf("Failed to load TERR file \"%s\": %s\n", filename, strerror(errno));
		return NULL;
	}

#ifdef DEBUG
	printf("Size: %lu (%lu MB)\n", st.st_size, (st.st_size + 512 * 1024) / (1024 * 1024));
#endif

	TERR* terr = (TERR*) malloc(sizeof(TERR));
	memset(terr, 0, sizeof(TERR));
	terr->size = st.st_size;
	terr->fd = open(filename, O_RDONLY);
	if(terr->fd == -1) {
		printf("Failed to load TERR file \"%s\": %s\n", filename, strerror(errno));
		free(terr);
		return NULL;
	}

	terr->map_size = st.st_size;
	if(terr->map_size % 4096) {
		terr->map_size += 4096 - (terr->map_size % 4096);
	}

	terr->file = mmap(NULL, terr->map_size, PROT_READ, MAP_PRIVATE, terr->fd, 0);
	if(terr->file == MAP_FAILED) {
		printf("Failed to map TERR file \"%s\": %s\n", filename, strerror(errno));
		close(terr->fd);
		free(terr);
		return NULL;
	}

#ifdef DEBUG
	printf("TERR mapped to %p\n", terr->file);
#endif

	CFormDescriptor* header = (CFormDescriptor*) terr->file;
	if(header->magic != 0x4D524652) { /* CFormDescriptor */
		printf("Invalid magic: 0x%08X\n", header->magic);
		goto error;
	}

#ifdef DEBUG
	printf("CFormDescriptor size: %lu\n", header->size);
#endif

	CFormDescriptor* footer = (CFormDescriptor*) (terr->file + header->size + sizeof(CFormDescriptor));
	if(footer->magic != 0x4D524652) { /* CFormDescriptor */
		printf("Invalid footer magic: 0x%08X\n", header->magic);
		goto error;
	}

	if(footer->type != 0x544F4F46) { /* FOOT */
		printf("Invalid footer type: 0x%08X\n", footer->type);
		goto error;
	}

	if(header->type != 0x52524554) { /* TERR */
		printf("Not a TERR file: 0x%08X\n", header->type);
		goto error;
	}

	for(size_t pos = sizeof(CFormDescriptor); pos < header->size;) {
		CChunkDescriptor* chunk = (CChunkDescriptor*) (terr->file + pos);
#ifdef DEBUG
		printf("Chunk: 0x%08X, size=0x%lX, data=0x%08lX (0x%08lX)\n", chunk->type, chunk->size, chunk->offset, pos);
#endif
		void* data = (void*) &chunk[1] + chunk->offset;
		pos += chunk->size + sizeof(CChunkDescriptor);

		switch(chunk->type) {
			case 0x4E414843: /* CHAN */
				terr->chan = data;
				break;
			case 0x41544144: /* DATA */
				terr->data = data;
				break;
			default:
				printf("Unknown chunk type: 0x%08X\n", chunk->type);
				break;
		}

		if(chunk->size == 0) {
			break;
		}
	}

	if(!TERRParseChan(terr)) {
		goto error;
	}

	if(!TERRParseData(terr)) {
		goto error;
	}

	if(!TERRInitGPU(terr)) {
		goto error;
	}

	terr->scale = 1.0f;

	return terr;

error:
	if(terr->heightmap) {
		free(terr->heightmap);
	}
	munmap(terr->file, terr->map_size);
	close(terr->fd);
	free(terr);
	return NULL;
}

static bool TERRParseChan(TERR* terr)
{
	/* SubMeshConfiguration */
	TerrainHeader* hdr = (TerrainHeader*) terr->chan;
#ifdef DEBUG
	printf("config=%d, unk1=0x%X, unk2=0x%X, unk3=0x%X, flag=%d\n",
			hdr->config, hdr->unknown1, hdr->unknown2, hdr->unknown3, hdr->flag);
	printf("tile_element_dimension=%d, quad_tree_depth=%d, lines=%d\n",
			hdr->tile_element_dimension, hdr->quad_tree_depth, hdr->lines);
#endif

	u32* ptr = (u32*) &hdr[1];
	for(unsigned int i = 0; i < hdr->lines; i++) {
		ptr += 2 * *ptr + 1;
	}

	TerrainHeader2* hdr2 = (TerrainHeader2*) ptr;
#ifdef DEBUG
	printf("clutter_models_per_sample=%d, clutter_tile_max_instances=%d, clutter_cull_resolution=%d,\n"
			"runtime_id=%08X-%04X-%04X-%04X-%012lX, texture_id=%08X-%04X-%04X-%04X-%012lX\n",
			hdr2->clutter_models_per_sample, hdr2->clutter_tile_max_instances, hdr2->clutter_cull_resolution,
			hdr2->runtime_id.a, hdr2->runtime_id.b, hdr2->runtime_id.c, (unsigned int) (U64B(hdr2->runtime_id.d) >> 48), U64B(hdr2->runtime_id.d) & 0xFFFFFFFFFFFFL,
			hdr2->texture_id.a, hdr2->texture_id.b, hdr2->texture_id.c, (unsigned int) (U64B(hdr2->texture_id.d) >> 48), U64B(hdr2->texture_id.d) & 0xFFFFFFFFFFFFL);
#endif

	terr->header = hdr;
	terr->header2 = hdr2;

	TerrainSpatialNodeParameters* spatial = (TerrainSpatialNodeParameters*) &hdr2[1];
#ifdef DEBUG
	printf("Spatial: flags=0x%08X, elevation_midpoint=%d, elevation_range=%d, terrain_dimension=%d,\n"
			"grid_x=%d, grid_y=%d, uv_scale=(%d,%d), uv_off=(%g,%g),\n"
			"tex_tiling_1=(%g,%g), tex_tiling_2=(%g,%g), bounds=<min=(%g,%g,%g),max=(%g,%g,%g)>,\n"
			"layer_scale_offset_count=%u\n",
			spatial->node_flags, spatial->elevation_midpoint, spatial->elevation_range, spatial->terrain_dimension,
			spatial->grid_resolution_x, spatial->grid_resolution_y,
			spatial->uv_scale.x, spatial->uv_scale.y, spatial->uv_offset.x, spatial->uv_offset.y,
			spatial->texture_tiling_1.x, spatial->texture_tiling_1.y,
			spatial->texture_tiling_2.x, spatial->texture_tiling_2.y,
			spatial->bounding_box.min.x, spatial->bounding_box.min.y, spatial->bounding_box.min.z,
			spatial->bounding_box.max.x, spatial->bounding_box.max.y, spatial->bounding_box.max.z,
			spatial->layer_scale_offset_count);
#endif

	ptr = (u32*) &spatial[1] + spatial->layer_scale_offset_count * 2;
	u32 cnt = *ptr;
	ptr++;
	for(unsigned int i = 0; i < cnt; i++) {
		ptr += 2 * *ptr + 1;
	}

	if(!hdr->flag) {
		TerrainLODParameters* params = (TerrainLODParameters*) ptr;
		terr->lod_params = params;
#ifdef DEBUG
		printf("LOD: level=%d, dist_thr=%d, screen_size_scale=%d, tessellation=%d, flags=0x%08X, count=%d\n",
				params->level, params->distance_threshold, params->screen_size_scale,
				params->tessellation_factor, params->flags, params->count);
#endif
		ptr = (u32*) &params[1];
		ptr += params->count * 2;
	}

	/* VertexStreamDescription */
	TerrainVertexStreamDescription* vtxdesc = (TerrainVertexStreamDescription*) ptr;
	terr->vtxdesc = vtxdesc;
#ifdef DEBUG
	printf("VTX: flags=0x%X, size=(%d,%d), tile_dimensions=%d, index_count=%d\n", vtxdesc->stream_flags, vtxdesc->size.x,
			vtxdesc->size.y, vtxdesc->tile_dimensions, vtxdesc->index_count);
#endif

	ptr = (u32*) &vtxdesc[1];
	terr->dimension_count = *ptr;
	ptr++;
#ifdef DEBUG
	printf("dimension_count=%d\n", terr->dimension_count);
#endif
	terr->dimensions = (Vec2i*) ptr;
	ptr += terr->dimension_count * 2;

#ifdef DEBUG
	for(unsigned int i = 0; i < terr->dimension_count; i++) {
		Vec2i* dim = &terr->dimensions[i];
		printf("dimension[%d] = (%d,%d)\n", i, dim->x, dim->y);
	}
#endif

	terr->index_count = *ptr;
	ptr++;
#ifdef DEBUG
	printf("index=%d\n", terr->dimension_count);
#endif
	terr->index_buffer = ptr;
	ptr += terr->index_count;

#ifdef DEBUG
	printf("data_size=%d\n", *ptr);
#endif
	ptr = (u32*) ((u8*) &ptr[1] + *ptr);

	terr->channel_count = *ptr;
	ptr++;
#ifdef DEBUG
	printf("channel_count=%X\n", terr->channel_count);
#endif
	terr->channel_desc = (TerrainChannelDescription*) ptr;

#ifdef DEBUG
	for(unsigned int i = 0; i < terr->channel_count; i++) {
		TerrainChannelDescription* desc = &terr->channel_desc[i];
		printf("CH%d: num=%d, format=%d, stream=%d, elements=%d, stride=%d, size=%d, lods=%d, active=%d\n",
				i, desc->channel_number, desc->format, desc->stream_selector, desc->element_count,
				desc->stride, desc->data_size, desc->lod_count, desc->active);
	}
#endif

	return true;
}

bool TERRParseData(TERR* terr)
{
	unsigned int tile_size = terr->vtxdesc->tile_dimensions;
	Vec2i grid_size = terr->dimensions[0];
	Vec2i size = terr->vtxdesc->size;

	terr->width = size.x;
	terr->height = size.y;

#ifdef DEBUG
	printf("terrain size: %dx%d\n", terr->width, terr->height);
#endif

	float* heightmap = (float*) malloc(size.x * size.y * sizeof(float));
	if(!heightmap) {
		printf("Failed to allocate memory: %s\n", strerror(errno));
		return false;
	}
	memset(heightmap, 0, size.x * size.y * sizeof(float));

	terr->heightmap = heightmap;

	size_t tile_bytes = 0;
	for(unsigned int i = 0; i < terr->channel_count; i++) {
		TerrainChannelDescription* desc = &terr->channel_desc[i];
		if(desc->active) {
			tile_bytes += desc->data_size;
		}
	}

#ifdef DEBUG
	printf("Tile bytes: %lu\n", tile_bytes);
#endif

	float hmin = *((float*) terr->data);
	float hmax = hmin;
	for(unsigned int y = 0; y < grid_size.y; y++) {
		for(unsigned int x = 0; x < grid_size.x; x++) {
			unsigned int idx = y * grid_size.x + x;
			void* tile = (void*) terr->data + idx * tile_bytes;
			float* height = (float*) tile;
			for(unsigned int py = 0; py < tile_size; py++) {
				for(unsigned int px = 0; px < tile_size; px++) {
					float src = height[py * tile_size + px];
					unsigned int pos_x = x * tile_size + px;
					unsigned int pos_y = y * tile_size + py;

					if(pos_x < size.x && pos_y < size.y) {
						/* flip around Y */
						unsigned int pos_yf = terr->height - pos_y - 1;
						heightmap[pos_yf * size.x + pos_x] = src;
						if(src < hmin) {
							hmin = src;
						}
						if(src > hmax) {
							hmax = src;
						}
					}
				}
			}
		}
	}

	terr->height_min = hmin;
	terr->height_max = hmax;

#ifdef DEBUG
	printf("terrain height range: %g - %g\n", hmin, hmax);
#endif

	return true;
}

void TERRClose(TERR* terr)
{
	if(terr->heightmap_texid != 0) {
		glDeleteTextures(1, &terr->heightmap_texid);
	}

	if(terr->shader != 0) {
		GXDestroyShader(terr->shader);
	}

	if(terr->vbo != 0) {
		glDeleteBuffers(1, &terr->vbo);
	}

	if(terr->vao != 0) {
		glDeleteVertexArrays(1, &terr->vao);
	}

	if(terr->heightmap) {
		free(terr->heightmap);
	}

	munmap(terr->file, terr->map_size);
	close(terr->fd);
	free(terr);
}

static bool TERRInitGPU(TERR* terr)
{
	/* generate textures */
	GL_ERROR();
	glGenTextures(1, &terr->heightmap_texid);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, terr->heightmap_texid);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, terr->width, terr->height, 0, GL_RED, GL_FLOAT, terr->heightmap);
	glGenerateMipmap(GL_TEXTURE_2D);
	GL_ERROR();

	/* generate patch vertices: 5 floats per vertex (X/Y/Z, U/V) */
	int max_tess_level;
	glGetIntegerv(GL_MAX_TESS_GEN_LEVEL, &max_tess_level);
	terr->max_tess_level = max_tess_level;

	unsigned int vtxcnt_x = terr->width / max_tess_level;
	unsigned int vtxcnt_y = terr->height / max_tess_level;
	if(vtxcnt_x < 1) {
		vtxcnt_x = 1;
	}
	if(vtxcnt_y < 1) {
		vtxcnt_y = 1;
	}

	unsigned int patchcnt = vtxcnt_x * vtxcnt_y;
	unsigned int vtxcnt = patchcnt * 4;
	terr->patchcnt = patchcnt;
	terr->vtxcnt = vtxcnt;

#ifdef DEBUG
	printf("vertices: %ux%u = %u\n", vtxcnt_x, vtxcnt_y, vtxcnt);
#endif

	float* vertices = (float*) malloc(vtxcnt * sizeof(float) * 5);
	float* ptr = vertices;
	float width = terr->width;
	float height = terr->height;
	for(unsigned int x = 0; x < vtxcnt_x; x++) {
		for(unsigned int y = 0; y < vtxcnt_y; y++) {
			*(ptr++) = -width / 2.0f + x * width / (float) vtxcnt_x;		/* X */
			*(ptr++) = 0;								/* Y */
			*(ptr++) = -height / 2.0f + y * height / (float) vtxcnt_y;		/* Z */
			*(ptr++) = x / (float) vtxcnt_x;					/* U */
			*(ptr++) = y / (float) vtxcnt_y;					/* V */

			*(ptr++) = -width / 2.0f + (x + 1) * width / (float) vtxcnt_x;		/* X */
			*(ptr++) = 0;								/* Y */
			*(ptr++) = -height / 2.0f + y * height / (float) vtxcnt_y;		/* Z */
			*(ptr++) = (x + 1) / (float) vtxcnt_x;					/* U */
			*(ptr++) = y / (float) vtxcnt_y;					/* V */

			*(ptr++) = -width / 2.0f + x * width / (float) vtxcnt_x;		/* X */
			*(ptr++) = 0;								/* Y */
			*(ptr++) = -height / 2.0f + (y + 1) * height / (float) vtxcnt_y;	/* Z */
			*(ptr++) = x / (float) vtxcnt_x;					/* U */
			*(ptr++) = (y + 1) / (float) vtxcnt_y;					/* V */

			*(ptr++) = -width / 2.0f + (x + 1) * width / (float) vtxcnt_x;		/* X */
			*(ptr++) = 0;								/* Y */
			*(ptr++) = -height / 2.0f + (y + 1) * height / (float) vtxcnt_y;	/* Z */
			*(ptr++) = (x + 1) / (float) vtxcnt_x;					/* U */
			*(ptr++) = (y + 1) / (float) vtxcnt_y;					/* V */
		}
	}

	glGenVertexArrays(1, &terr->vao);
	glBindVertexArray(terr->vao);

	glGenBuffers(1, &terr->vbo);
	glBindBuffer(GL_ARRAY_BUFFER, terr->vbo);
	glBufferData(GL_ARRAY_BUFFER, vtxcnt * 5 * sizeof(float), vertices, GL_STATIC_DRAW);

	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*) 0);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*) (sizeof(float) * 3));
	glEnableVertexAttribArray(1);

	glPatchParameteri(GL_PATCH_VERTICES, 4);

	GL_ERROR();

	free(vertices);

	terr->shader = GXCreateShader(terr_vert, terr_frag, terr_tesc, terr_tese);
	terr->shader_model = glGetUniformLocation(terr->shader, "model");
	terr->shader_view = glGetUniformLocation(terr->shader, "view");
	terr->shader_projection = glGetUniformLocation(terr->shader, "projection");
	terr->shader_scale = glGetUniformLocation(terr->shader, "scale");
	terr->shader_heightmap = glGetUniformLocation(terr->shader, "heightmap");
	terr->shader_maxtes = glGetUniformLocation(terr->shader, "MAX_TESS_LEVEL");
	terr->shader_heightrange = glGetUniformLocation(terr->shader, "heightrange");

	if(terr->shader_model == -1) {
		printf("model uniform not found\n");
		return false;
	}

	if(terr->shader_view == -1) {
		printf("view uniform not found\n");
		return false;
	}

	if(terr->shader_projection == -1) {
		printf("projection uniform not found\n");
		return false;
	}

	if(terr->shader_heightmap == -1) {
		printf("heightmap uniform not found\n");
		return false;
	}

	if(terr->shader_scale == -1) {
		printf("scale uniform not found\n");
		return false;
	}

	if(terr->shader_maxtes == -1) {
		printf("MAX_TESS_LEVEL uniform not found\n");
		return false;
	}

	if(terr->shader_heightrange == -1) {
		printf("heightrange uniform not found\n");
		return false;
	}

	return true;
}

void TERRDraw(TERR* terr, Mtx44* projection, Mtx44* view)
{
	Mtx44 model;

	MTX44Identity(&model);

	GL_ERROR();
	glUseProgram(terr->shader);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, terr->heightmap_texid);
	glUniform1i(terr->shader_heightmap, 0);
	glUniform1i(terr->shader_maxtes, terr->max_tess_level);
	glUniform1f(terr->shader_scale, terr->scale);
	glUniform2f(terr->shader_heightrange, terr->height_min, terr->height_max);
	glUniformMatrix4fv(terr->shader_model, 1, 0, model.a);
	glUniformMatrix4fv(terr->shader_view, 1, 0, view->a);
	glUniformMatrix4fv(terr->shader_projection, 1, 0, projection->a);
	glBindVertexArray(terr->vao);
	glDrawArrays(GL_PATCHES, 0, terr->vtxcnt);
	GL_ERROR();
}

/******************************************************************************/
void TERRDump(TERR* terr, const char* filename)
{
	/* dump terrain to heightmap BMP */
	BMP bmp;
	bmp.bfType = 0x4D42;
	bmp.bfSize = sizeof(BMP) + terr->width * terr->height * 3;
	bmp.bfReserved = 0;
	bmp.bfOffBits = sizeof(BMP);
	bmp.biSize = 40;
	bmp.biWidth = terr->width;
	bmp.biHeight = terr->height;
	bmp.biPlanes = 1;
	bmp.biBitCount = 24;
	bmp.biCompression = 0;
	bmp.biSizeImage = 0;
	bmp.biXPelsPerMeter = 0;
	bmp.biYPelsPerMeter = 0;
	bmp.biClrUsed = 0;
	bmp.biClrImportant = 0;

	printf("Dumping terrain height map to %s\n", filename);
	FILE* out = fopen(filename, "wb");
	if(!out) {
		printf("Failed to dump terrain height map to %s: %s\n", filename, strerror(errno));
		return;
	}
	fwrite(&bmp, sizeof(BMP), 1, out);

	u8* buf = (u8*) malloc(terr->width * terr->height * 3);
	memset(buf, 0, terr->width * terr->height * 3);
	float scale = 1.0f / (terr->height_max - terr->height_min);
	for(unsigned int y = 0; y < terr->height; y++) {
		for(unsigned int x = 0; x < terr->width; x++) {
			float height = terr->heightmap[y * terr->width + x];
			float intensity = (height - terr->height_min) * scale;
			u8 color = intensity * 255.0f;
			unsigned int py = terr->height - y - 1;
			buf[(py * terr->width + x) * 3 + 0] = color;
			buf[(py * terr->width + x) * 3 + 1] = color;
			buf[(py * terr->width + x) * 3 + 2] = color;
		}
	}
	fwrite(buf, terr->width * terr->height * 3, 1, out);
	free(buf);

	fclose(out);
}
