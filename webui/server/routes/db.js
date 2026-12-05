const express = require('express');
const router = express.Router();

const restify = require('express-restify-mongoose')

const Subscriber = require('../models/subscriber');
restify.serve(router, Subscriber, {
  prefix: '',
  version: '',
  idProperty: 'imsi'
});

const Eir = require('../models/eir');
restify.serve(router, Eir, { prefix: '', version: '' });

const Profile = require('../models/profile');
restify.serve(router, Profile, {
  prefix: '',
  version: ''
});

/*
 * JWT authentication loads the current account into req.user. Only an
 * admin may create or delete accounts or edit another account. A non-admin
 * may only change their own password. The edit form posts the whole
 * document, so drop other fields (roles, username) rather than reject it.
 */
const Account = require('../models/account');

const isAdmin = req =>
  Array.isArray(req.user.roles) && req.user.roles.indexOf('admin') !== -1;

const requireAdmin = (req, res, next) =>
  isAdmin(req) ? next() : res.sendStatus(403);

restify.serve(router, Account, {
  prefix: '',
  version: '',
  idProperty: 'username',
  preRead: (req, res, next) => {
    /*
     * hash and salt are select:false in the schema, but the select,
     * distinct, query and sort options can still reach them. The UI
     * does not send any of these for accounts.
     */
    req.erm.query = {};
    next();
  },
  preCreate: requireAdmin,
  preUpdate: (req, res, next) => {
    if (isAdmin(req))
      return next();

    if (req.params.id !== req.user.username)
      return res.sendStatus(403);

    const body = {};
    ['hash', 'salt'].forEach(key => {
      if (req.body && req.body[key] !== undefined)
        body[key] = req.body[key];
    });
    req.body = body;
    next();
  },
  preDelete: requireAdmin
});

module.exports = router;