import unittest

import updates as u


class UpdateTests(unittest.TestCase):
    def setUp(self):
        self.header = u.HEADER.read_text()
        self.web = u.local_groups(self.header)
        for group in self.web.values():
            for key in u.LOCAL:
                group.pop(key, None)
        self.web.update(dict.fromkeys(u.IGNORED, {}))

    def test_existing(self):
        self.assertEqual(self.header, u.sync_enums(self.header, self.web))

    def test_add_and_repeat(self):
        self.web["CAAttributeType"]["CAAttributeTypeTest"] = 60000
        updated = u.sync_enums(self.header, self.web)
        self.assertIn("CAAttributeTypeTest = 60000,", updated)
        self.assertEqual(updated, u.sync_enums(updated, self.web))

    def test_review(self):
        group = self.web["CAAttributeType"]
        for value in (None, 42, 65536):
            if value is None:
                group.pop("CAAttributeTypeColor")
            else:
                group["CAAttributeTypeColor"] = value
            with self.assertRaises(ValueError):
                u.sync_enums(self.header, self.web)
        group["CAAttributeTypeColor"] = 23
        group["CAAttributeTypeOverflow"] = 65536
        with self.assertRaises(ValueError):
            u.sync_enums(self.header, self.web)

    def test_unknown_group(self):
        self.web["New"] = {}
        with self.assertRaises(ValueError):
            u.sync_enums(self.header, self.web)

    def test_parser(self):
        data = u.parse_web("var ENUMS={Service:{Test:1e3},CADiaryCauseType:{none:0}};")
        self.assertEqual(data["HomeeService"]["ServiceTest"], 1000)
        self.assertEqual(data["CADiaryCauseType"]["CADiaryCauseTypeNone"], 0)
        for bad in ["", "var ENUMS={A:{X:1,X:2}};", "var ENUMS={A:{X:f()}};"]:
            with self.assertRaises(ValueError):
                u.parse_web(bad)

    def test_core(self):
        index = '"title": "homee Core | 2.9.9", "title": "homee Core | 2.10.0"'
        link = 'href="https://cdn.update.hom.ee/stable/homee_cube_2.10.0-1234abcd.tar.gz"'
        def get(url):
            return link if url.endswith("2-10-0") else index
        self.assertEqual(u.stable_core(get), "2.10.0+1234abcd")
        with self.assertRaises(ValueError):
            u.stable_core(lambda url: get(url).replace("/stable/", "/beta/"))
        with self.assertRaises(ValueError):
            u.sync_core('this->version = "2.11.0+12345678";', "2.10.0+1234abcd")

    def test_registry(self):
        files = u.dependencies(lambda url: '{"version":{"name":"99.0.0"}}')
        for content in files.values():
            self.assertIn("^99.0.0", content)


if __name__ == "__main__":
    unittest.main()
