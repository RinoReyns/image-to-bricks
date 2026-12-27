"""--shape-views without a GPU: the blend weights (which picture each voxel follows), the sampler hook that mixes the
per-picture predictions (dense and sparse latents, undone afterwards), and the TRELLIS.2 stage runner for both modes
with numpy standing in for torch."""

import contextlib
import sys
import types
from collections.abc import Iterator
from dataclasses import dataclass, field

import numpy as np
import support
from images_to_model_helpers import assert_raises
from PIL import Image

from image_to_bricks.images_to_model.multi_view_blending import (
    BlendSettings,
    ViewConditions,
    blend_sampler_predictions,
    centre_grid_indices,
    compute_view_weights,
    find_camera_vectors,
)
from image_to_bricks.images_to_model.multi_view_shape import BLEND_MODE, BLEND_TEMPERATURE, CONCAT_MODE
from image_to_bricks.images_to_model.trellis_engine import (
    HIGH_RESOLUTION,
    LOW_RESOLUTION,
    TrellisShapeGenerator,
    locate_grid_cells,
)
from image_to_bricks.images_to_model.type_aliases import AnyArray, FloatArray

FOUR_VIEWS = ("front", "left", "back", "right")
TOKENS = 5
CHANNELS = 3
BLENDED_SAMPLE = "blended"  # what the fake pipeline's stages record when a sampler call went through the hook


class NumpyBackend:
    """TensorBackend for numpy arrays."""

    def to_numpy(self, tensor: object) -> AnyArray:
        """The array itself."""
        return np.asarray(tensor)

    def to_tensor_like(self, values: FloatArray, tensor: object) -> object:
        """values with the number type of tensor."""
        return np.asarray(values, dtype=np.asarray(tensor).dtype)


@dataclass
class FakeSparse:
    """A SparseTensor: coords [n, 4], feats [n, channels]."""

    coords: AnyArray
    feats: AnyArray

    def replace(self, feats: object) -> "FakeSparse":
        """Same coords, new features."""
        return FakeSparse(self.coords, np.asarray(feats))


class FakeSampler:
    """A sampler whose _inference_model returns a constant field: the condition's first value."""

    def _inference_model(self, _model: object, x_t: object, _t: float, cond: object, **_options: object) -> object:
        value = float(np.asarray(cond).ravel()[0])
        if isinstance(x_t, FakeSparse):
            return x_t.replace(np.full(x_t.feats.shape, value))
        return np.full(np.asarray(x_t).shape, value)


def make_blending() -> BlendSettings:
    return BlendSettings(centre_grid_indices, BLEND_TEMPERATURE, NumpyBackend())


def test_each_voxel_follows_the_camera_it_faces_and_the_weights_sum_to_one() -> None:
    positions = np.array([[0.0, 0.0, 1.0], [-1.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 0.0, -1.0], [0.0, 0.0, 0.0]])
    weights = compute_view_weights(positions, FOUR_VIEWS, BLEND_TEMPERATURE)
    assert np.allclose(weights.sum(axis=0), 1.0)
    assert [FOUR_VIEWS[index] for index in weights[:, :4].argmax(axis=0)] == ["front", "right", "left", "back"]
    assert np.allclose(weights[:, 4], 0.25), "the middle follows every picture equally"
    sharper = compute_view_weights(positions, FOUR_VIEWS, 2 * BLEND_TEMPERATURE)
    assert sharper[0, 0] > weights[0, 0]


def test_the_camera_vectors_are_those_of_the_colour_projection() -> None:
    assert find_camera_vectors(FOUR_VIEWS).tolist() == [[0, 0, 1], [1, 0, 0], [0, 0, -1], [-1, 0, 0]]


def test_trellis_grid_cells_are_centred_and_turned_y_up() -> None:
    assert centre_grid_indices(np.array([[0, 0, 0], [4, 2, 0]])).tolist() == [[-1.0, -0.5, 0.0], [1.0, 0.5, 0.0]]
    # TRELLIS is z up and its front looks along -y: the low-y cell is the front (+z), the high-z cell the top (+y)
    positions = locate_grid_cells(np.array([[1, 0, 1], [1, 2, 1], [1, 1, 2], [1, 1, 0]]))
    assert positions.tolist() == [[0.0, 0.0, 1.0], [0.0, 0.0, -1.0], [0.0, 1.0, 0.0], [0.0, -1.0, 0.0]]


def test_a_dense_latent_gets_the_weighted_sum_of_the_pictures_predictions() -> None:
    sampler = FakeSampler()
    front, right = np.array([1.0]), np.array([3.0])
    stage = ViewConditions(front, [front, right])
    latent = np.zeros((1, 2, 3, 1, 1))  # three cells along x: right flank (-x), middle, left flank
    with blend_sampler_predictions([sampler], [stage], ("front", "right"), make_blending()):
        blended = np.asarray(sampler._inference_model(None, latent, 0.5, front))
    expected_weights = compute_view_weights(
        centre_grid_indices(np.array([[0, 0, 0], [1, 0, 0], [2, 0, 0]])), ("front", "right"), BLEND_TEMPERATURE
    )
    assert np.allclose(blended[0, 0, :, 0, 0], expected_weights[0] * 1.0 + expected_weights[1] * 3.0)
    assert blended[0, 0, 0, 0, 0] > blended[0, 0, 2, 0, 0], "the -x cell leans to the right picture"
    assert "_inference_model" not in vars(sampler), "the sampler is as before after the block"


def test_a_sparse_latent_is_weighted_per_voxel_from_its_coords() -> None:
    sampler = FakeSampler()
    front, back = np.array([2.0]), np.array([-2.0])
    coords = np.array([[0, 0, 0, 0], [0, 0, 0, 4], [0, 0, 0, 2]])  # along z: back, front, middle
    latent = FakeSparse(coords, np.zeros((3, CHANNELS)))
    with blend_sampler_predictions(
        [sampler], [ViewConditions(front, [front, back])], ("front", "back"), make_blending()
    ):
        blended = sampler._inference_model(None, latent, 0.5, front)
    assert isinstance(blended, FakeSparse) and blended.coords is coords
    assert blended.feats[1, 0] > 1.9 and blended.feats[0, 0] < -1.9 and np.isclose(blended.feats[2, 0], 0.0)


def test_the_hook_is_removed_when_sampling_fails_and_rejects_unknown_conditions() -> None:
    sampler = FakeSampler()
    front = np.array([1.0])
    with (
        contextlib.suppress(LookupError),
        blend_sampler_predictions([sampler], [ViewConditions(front, [front])], ("front",), make_blending()),
    ):
        sampler._inference_model(None, np.zeros((1, 1, 1, 1, 1)), 0.5, np.array([1.0]))  # equal, not the same object
    assert "_inference_model" not in vars(sampler)


@dataclass
class FakeTensor:
    """A torch tensor's detach().cpu().numpy() chain."""

    values: AnyArray

    def detach(self) -> "FakeTensor":
        """Itself."""
        return self

    def cpu(self) -> "FakeTensor":
        """Itself."""
        return self

    def numpy(self) -> AnyArray:
        """The values."""
        return self.values


@dataclass
class FakeTrellisMesh:
    """A decoded mesh (z up): one triangle."""

    vertices: FakeTensor = field(default_factory=lambda: FakeTensor(np.array([[1.0, 2.0, 3.0], [0, 0, 0], [0, 0, 1]])))
    faces: FakeTensor = field(default_factory=lambda: FakeTensor(np.array([[0, 1, 2]], dtype=np.int32)))
    holes_filled: bool = False

    def fill_holes(self) -> None:
        """Remember the call."""
        self.holes_filled = True


@dataclass
class FakeTrellisPipeline:
    """The cascade stages of Trellis2ImageTo3DPipeline; every picture's features are its width, so they tell the
    pictures apart. The sampling stages call their sampler once and record what they got."""

    models: dict[str, object] = field(
        default_factory=lambda: {name: name for name in ("shape_slat_flow_model_512", "shape_slat_flow_model_1024")}
    )
    sparse_structure_sampler: FakeSampler = field(default_factory=FakeSampler)
    shape_slat_sampler: FakeSampler = field(default_factory=FakeSampler)
    calls: list[tuple[object, ...]] = field(default_factory=list)
    mesh: FakeTrellisMesh = field(default_factory=FakeTrellisMesh)

    def run(self, image: Image.Image, *, seed: int, pipeline_type: str) -> list[FakeTrellisMesh]:  # noqa: ARG002
        """Must not be called."""
        raise AssertionError("--shape-views calls the stages, not run()")

    def preprocess_image(self, image: Image.Image, /) -> Image.Image:
        """The picture unchanged."""
        return image

    def get_cond(self, image: list[Image.Image], resolution: int, /) -> dict[str, object]:
        """Features filled with picture width + resolution."""
        features = np.full((1, TOKENS, CHANNELS), float(image[0].width + resolution))
        return {"cond": features, "neg_cond": np.zeros_like(features)}

    def sample_sparse_structure(self, cond: dict[str, object], _resolution: int, /) -> object:
        """Record the condition's shape and one sampler call."""
        self.calls.append(
            ("structure", np.asarray(cond["cond"]).shape, self.sample_once(self.sparse_structure_sampler, cond))
        )
        return "coords"

    def sample_shape_slat_cascade(  # noqa: PLR0913, PLR0917 - TRELLIS.2's signature
        self,
        _lr_cond: dict[str, object],
        cond: dict[str, object],
        flow_model_lr: object,
        flow_model: object,
        lr_resolution: int,
        resolution: int,
        coords: object,
        _sampler_params: dict[str, object],
        _max_num_tokens: int,
        /,
    ) -> tuple[object, int]:
        """Record the models, resolutions, coords and one sampler call."""
        self.calls.append(
            (
                "cascade",
                flow_model_lr,
                flow_model,
                lr_resolution,
                resolution,
                coords,
                self.sample_once(self.shape_slat_sampler, cond),
            )
        )
        return "latent", resolution

    def decode_shape_slat(self, slat: object, resolution: int, /) -> tuple[list[FakeTrellisMesh], object]:
        """The one mesh."""
        self.calls.append(("decode", slat, resolution))
        return [self.mesh], None

    @staticmethod
    def sample_once(sampler: FakeSampler, cond: dict[str, object]) -> str:
        """BLENDED_SAMPLE when the sampler's inference is hooked, else the condition's first value."""
        if "_inference_model" in vars(sampler):
            sampler._inference_model(None, np.zeros((1, 1, 2, 2, 2)), 0.5, cond["cond"])
            return BLENDED_SAMPLE
        return str(float(np.asarray(cond["cond"]).ravel()[0]))


@contextlib.contextmanager
def numpy_as_torch() -> Iterator[list[int]]:
    """A 'torch' module made of numpy while the block runs; yields the seeds it was given."""
    seeds: list[int] = []
    fake = types.SimpleNamespace(
        cat=lambda arrays, dim: np.concatenate(arrays, axis=dim),
        zeros_like=np.zeros_like,
        manual_seed=seeds.append,
        no_grad=contextlib.nullcontext,
        as_tensor=lambda values, dtype, **_placement: np.asarray(values, dtype=dtype),
    )
    previous = sys.modules.get("torch")
    sys.modules["torch"] = fake  # type: ignore[assignment]
    try:
        yield seeds
    finally:
        if previous is None:
            del sys.modules["torch"]
        else:
            sys.modules["torch"] = previous


def make_generator(pipeline: FakeTrellisPipeline) -> TrellisShapeGenerator:
    """The adapter around the fake (its numpy attributes cannot match the protocol's mutable torch ones exactly)."""
    return TrellisShapeGenerator(pipeline)  # type: ignore[arg-type]


def make_pictures() -> dict[str, Image.Image]:
    return {name: Image.new("RGBA", (width, width), (9, 9, 9, 0)) for name, width in (("front", 10), ("right", 20))}


def test_concat_joins_the_pictures_features_along_the_tokens() -> None:
    pipeline = FakeTrellisPipeline()
    with numpy_as_torch() as seeds:
        mesh = make_generator(pipeline).generate_from_views(make_pictures(), 7, CONCAT_MODE)
    assert seeds == [7]
    structure, cascade, decode = pipeline.calls
    assert structure[:2] == ("structure", (1, 2 * TOKENS, CHANNELS)), "front and right features side by side"
    assert cascade[1:6] == (
        "shape_slat_flow_model_512",
        "shape_slat_flow_model_1024",
        LOW_RESOLUTION,
        HIGH_RESOLUTION,
        "coords",
    )
    assert cascade[6] == str(float(10 + HIGH_RESOLUTION)), "the high stage starts with the front picture's features"
    assert decode == ("decode", "latent", HIGH_RESOLUTION) and pipeline.mesh.holes_filled
    assert mesh.vertices.tolist()[0] == [1.0, 3.0, -2.0] and mesh.faces.dtype == np.int64, "y up, like generate()"


def test_blend_hooks_both_samplers_only_while_sampling() -> None:
    pipeline = FakeTrellisPipeline()
    with numpy_as_torch():
        make_generator(pipeline).generate_from_views(make_pictures(), 7, BLEND_MODE)
    structure, cascade, _decode = pipeline.calls
    assert structure == ("structure", (1, TOKENS, CHANNELS), BLENDED_SAMPLE), "the front picture's own features"
    assert cascade[-1] == BLENDED_SAMPLE
    assert "_inference_model" not in vars(pipeline.sparse_structure_sampler)
    assert "_inference_model" not in vars(pipeline.shape_slat_sampler)


def test_a_picture_without_transparency_is_refused() -> None:
    pictures = {"front": Image.new("RGBA", (4, 4), (1, 2, 3, 255)), "right": Image.new("RGBA", (4, 4), (0, 0, 0, 0))}
    with numpy_as_torch(), assert_raises(ValueError, "transparent"):
        make_generator(FakeTrellisPipeline()).generate_from_views(pictures, 7, CONCAT_MODE)


if __name__ == "__main__":
    support.run_tests(globals())
