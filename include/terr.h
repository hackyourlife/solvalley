#ifndef __TERR_H__
#define __TERR_H__

#include <stddef.h>
#include <GL/gl.h>
#include "types.h"

typedef struct {
	u32		x;
	u32		y;
} Vec2i;

typedef struct {
	u32		magic;
	u64		size;
	u64		unknown;
	u32		type;
	u32		version_a;
	u32		version_b;
} __attribute__((packed)) CFormDescriptor;

typedef struct {
	u32		type;
	u64		size;
	u32		unknown;
	u64		offset;
} __attribute__((packed)) CChunkDescriptor;

typedef struct {
	u8		config;
	u32		unknown1;
	u32		unknown2;
	u32		unknown3;
	/* submesh config */
	u8		flag;
	u32		tile_element_dimension;
	u32		quad_tree_depth;
	u32		lines;
	/* variable length stuff follows here */
} __attribute__((packed)) TerrainHeader;

typedef union {
	u8		raw[16];
	struct {
		u32	a;
		u16	b;
		u16	c;
		u64	d;
	};
} CObjectID;

typedef struct {
	Vec3f		min;
	Vec3f		max;
} __attribute__((packed)) CAABox;

typedef struct {
	u32		clutter_models_per_sample;
	u32		unknown;
	u32		clutter_tile_max_instances;
	u32		clutter_cull_resolution;
	CObjectID	runtime_id;
	CObjectID	texture_id;
} __attribute__((packed)) TerrainHeader2;

typedef struct {
	u32		node_flags;
	u32		elevation_midpoint;
	u32		elevation_range;
	u32		terrain_dimension;
	u32		grid_resolution_x;
	u32		grid_resolution_y;
	Vec2i		uv_scale;
	Vec2f		uv_offset;
	Vec2f		texture_tiling_1;
	Vec2f		texture_tiling_2;
	CAABox		bounding_box;
	u32		layer_scale_offset_count;
} __attribute__((packed)) TerrainSpatialNodeParameters;

typedef struct {
	u32		level;
	u32		distance_threshold;
	u32		screen_size_scale;
	u32		tessellation_factor;
	u32		flags;
	u32		count;
	Vec2f		layer_scale_offsets[0];
} __attribute__((packed)) TerrainLODParameters;

typedef struct {
	u8		channel_number;
	u8		format;
	u8		stream_selector;

	u32		element_count;
	u32		stride;
	u32		data_size;

	u32		derivedA4;
	u32		derivedA5;
	u32		derivedA6;
	u32		unknownA7;
	u32		lod_count;

	u32		unknown1;
	u32		unknown2;

	u8		bool0;
	u8		active;
} __attribute__((packed)) TerrainChannelDescription;

typedef struct {
	u8		stream_flags;
	Vec2i		size;
	u32		tile_dimensions;
	u32		index_count;
} __attribute__((packed)) TerrainVertexStreamDescription;

typedef struct {
	int		fd;
	size_t		size;
	size_t		map_size;
	void*		file;

	void*		chan;
	void*		data;

	TerrainHeader*	header;
	TerrainHeader2*	header2;
	TerrainSpatialNodeParameters* spatial;
	TerrainLODParameters* lod_params;
	TerrainVertexStreamDescription* vtxdesc;
	TerrainChannelDescription* channel_desc;
	Vec2i*		dimensions;
	u32*		index_buffer;
	unsigned	index_count;
	unsigned int	dimension_count;
	unsigned int	channel_count;

	unsigned int	width;
	unsigned int	height;
	float		height_min;
	float		height_max;
	float*		heightmap;

	GLuint		heightmap_texid;
	GLuint		vao;
	GLuint		vbo;
	unsigned int	vtxcnt;
	unsigned int	patchcnt;

	GLuint		shader;
	GLint		shader_maxtes;
	GLint		shader_model;
	GLint		shader_view;
	GLint		shader_projection;
	GLint		shader_scale;
	GLint		shader_heightmap;
	GLint		shader_heightrange;

	float		scale;
	int		max_tess_level;
} TERR;

TERR*	TERROpen(const char* filename);
void	TERRClose(TERR* terr);
void	TERRDraw(TERR* terr, Mtx44* projection, Mtx44* view);
void	TERRDump(TERR* terr, const char* filename);

#endif
